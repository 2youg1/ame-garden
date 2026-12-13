#pragma once
// A branch is a chain of rigid internodes. Every child inherits its
// parent's rotation about the knot. Petioles bend about local joints
// under a travelling gust and the brief load of rain on the leaf.
namespace momiji {
struct Knock{float time,amplitude;};
struct Joint {
 uint parent,first,last;
 V pivot,axis;
 float limit,travel,frequency,phase,loss;
 uint rings=0,sides=0,begin=0,end=0;
 V tip;
 vector<Knock> load;
};
inline vector<Joint> joints;
inline vector<V> still,normal;
inline uint joint(uint parent,V root,V tip,float compliance,float frequency,uint salt){
 RNG r(salt);
 V pole=(cross((tip-root).unit(),-Y)+.28f*r.unit()+.19f*Y).unit();
 float lag=dot(root-pondOrigin,V(.15f,-.097f,-.173f));

 joints.push_back({parent,arbour.last(),arbour.last(),root,pole,compliance,lag,
  frequency*r.f(.891f,1.16f),r.a(),r.f(7.19f,15.f)});
 joints.back().begin=arbour.face.size();
 joints.back().tip=tip;
 return joints.size()-1;
}
inline void closeJoint(uint id){
 auto&j=joints[id];j.last=arbour.last();j.end=arbour.face.size();
}
inline void capture(){
 still=arbour.p;
 normal.resize(still.size());
 for(uint i=0;i<normal.size();i++)normal[i]=arbour.at[i].n;
}
inline float response(const Joint &j,float time){
 float t=time-j.travel;
 float wave=.53f*sinf(2.87f*t+.67f)+.31f*sinf(4.12f*t)+.16f*cosf(7.6f*t-.47f);
 float gust=.19f+.81f*expf(-sq((t-1.91f)*1.64f))+.33f*expf(-sq((t-3.17f)*2.97f));
 float load=wave*gust;
 float phase=j.frequency*t+j.phase;
 float flutter=(.55f*gust+.11f)*sinf(phase);
 float ring=0.f;
 for(const auto &impact:j.load){
  float dt=time-impact.time;
  if(dt>=0&&dt<1.637f)
   ring+=sinf(dt*j.frequency)*expf(-dt*j.loss)*impact.amplitude;
 }
 return j.limit*(load+flutter)+ring;
}
inline Basis flex(const Joint &j,const Basis &parent,float time){
 V origin=parent.at(j.pivot);
 Basis b=parent.turn(parent.vec(j.axis),response(j,time));
 b.p=origin-b.vec(j.pivot);
 if(!j.parent)b.p+=swayBranch(j.pivot)*canopyMotion(time);
 return b;
}
inline Basis atJoint(uint k,float time){
 if(k==0)return Basis{};
 const Joint &j=joints[k];
 return flex(j,atJoint(j.parent,time),time);
}
inline void solve(float time,vector<Basis>&frame){
 frame.resize(joints.size());
 for(uint k=1;k<frame.size();k++){
  const auto &j=joints[k];
  frame[k]=flex(j,frame[j.parent],time);
 }
}
inline void bend(){
 vector<Basis> open,shut;
 float delta=cfg.quality>0?cfg.shutter*.5f:0;
 solve(cfg.clock-delta,open);solve(cfg.clock+delta,shut);
 #pragma omp parallel for schedule(static)
 for(int i=1;i<int(joints.size());++i){
  const Joint &j=joints[i];
  const Basis &a=open[i],&b=shut[i];
  for(uint k=j.first;k<j.last;k++){
   arbour.p[k]=a.at(still[k]);arbour.q[k]=b.at(still[k]);
   arbour.at[k].n=(a.vec(normal[k])+b.vec(normal[k]))*.5f;
  }
 }
}
}
