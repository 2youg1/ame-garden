#pragma once
#include "data.h"
inline V shootSway(V,float);
// Seven lobes share a petiole and the basal part of each sinus.
// Distances in leaf coordinates are multiples of the main vein length.
struct Palm {
 V p,axis,right,normal;
 float length,phase,twist,cup,arc,down,bow,breadth=1;
 float ang[7],span[7],notch[8];
 // The tip and curled margin share the same midrib and sinuses.
 // Defaults preserve the morphology used by the macro lenses.
 float tipFall=0,edgeRoll=0,curlBias=0;
 Palm(V root,V toward,V facing,float len,uint seed,float droop=.18f,float bend=1) :
 p(root),axis(toward.unit()),right(cross(axis,facing).unit()),normal(cross(right,axis)),length(len),down(droop) {
  RNG r(seed);
  phase=r.a();twist=r.b()*.122f*bend;cup=r.f(.042f,.169f)*bend;arc=r.f(-.11f,.092f)*bend;bow=r.f(-.071f,.11f)*bend;
  const float angles[]={-119.f,-79.f,-38.6f,0,38.6f,79.f,119.f};
  const float sizes[]={.446f,.763f,.929f,1,.929f,.763f,.446f};
  const float cuts[]={.082f,.191f,.256f,.307f,.307f,.256f,.191f,.082f};
  float wide=r.f(.918f,1.061f);
  for(int i=0;i<7;i++){
   ang[i]=i==3?0.f:(angles[i]+r.b()*3.25f)*wide*rad;
   span[i]=i==3?1.f:sizes[i]*r.f(.88f,1.11f);
  }
  for(int j=0;j<8;j++)notch[j]=cuts[j]*r.f(.82f,1.18f);
 }
 inline float theta(int idx,int sign)const{return abs(idx+sign-3)<=3?(ang[idx+sign]-ang[idx])*.5f:sign*.582f;}
 inline float cut(int idx,int sign)const{return notch[idx+(sign>0)]*cosf(theta(idx,sign))/span[idx];}
 V shape(int idx,float u,float v,float tooth=0)const{
  float a=ang[idx],len=span[idx],c=cosf(a),s=sinf(a);
  int sign=u<0?-1:1;
  float dt=theta(idx,sign),sinus=notch[idx+(sign>0)],t0=sinus*cosf(dt)/len;
  float width=sinus*abs(sinf(dt));
  if(tipFall!=0&&abs(u)<1.f){
   // Left and right notches have different depths. Interpolate
   // towards one shared midrib before evaluating the surface.
   float blend=ss(0.f,1.f,abs(u));
   float otherWidth=notch[idx+(sign<0)]*abs(sinf(theta(idx,-sign)));
   t0=mix(.5f*(t0+cut(idx,-sign)),t0,blend);
   width=mix(.5f*(width+otherWidth),width,blend);
  }
  float t=sat((v-t0)/(1-t0));
  float maxWid=breadth*len*(idx==3?.138f:.157f);
  float envelope= mix(width,maxWid,ss(0,.27f,t))*(1-.63f*ss(.17f,1.f,t)-.37f*ss(.07f,.84f,t));
  envelope=mix(envelope,width,.21f*(1-t));
  envelope+=.013f*len*ss(.45f,.86f,t)*ss(1.f,.873f,t);
  envelope=mix(envelope,.24f*len*(1-t),ss(.74f,.918f,t));
  envelope+=len*tooth*ss(.02f,.22f,t)*ss(.912f,.61f,t);
  if(tipFall!=0)envelope+=.011f*len*ss(.55f,.812f,t)*ss(1.f,.875f,t);
  if(v<=t0)envelope=width*v/max(t0,.0001f);
  float side=envelope*u+.024f*len*sinf(phase+idx*2.f)*ss(.06f,.78f,t)+.034f*len*sinf(phase*9+idx)*ss(.68f,1.f,t);
  float fore=v*len+tooth*len*.62f*abs(u);
  float x=c*side+s*fore,y=c*fore-s*side;
  float L2=x*x+y*y;
  float h=cup*(y-L2*1.18f)+twist*x*y+arc*x*x+bow*y*y*y;
  h-=abs(u)*envelope*(.15f+.14f*sinf(a*6+phase+v*5))*ss(0,.16f,t);
  // Taper corrugation at the true sinus. Adjacent lobes can have
  // different lengths but must meet at the same point in 3D.
  float joint=tipFall==0?1.f:ss(.001f,.144f,t);
  h+=joint*.019f*len*sinf(21*x+phase+8*y)*ss(.04f,.69f,L2);
  h+=joint*.0095f*len*cosf(9*y-7*x+phase*2.3f)*ss(.11f,.77f,L2);
  h+=envelope*.053f*u*u*sinf(22*y+42*x+phase);
  h+=.036f*len*sinf(phase*5+idx*5.f)*ss(.49f,.97f,t);
  h+=joint*.0017f*envelope*(cosf(49*v+phase+u*2.f)+sinf(u*24.f));
  float waterLoad=down*L2;
  if(tipFall!=0){
   // Bending is greatest in the distal third. Lateral lobes bend
   // less. A free edge curls away from its vein and returns smoothly
   // to the seam at either end of the lobe.
   float distal=ss(.527f,1.f,t);
   float roll=ss(.068f,.519f,t)*ss(1.f,.824f,t);
   float drop=tipFall*sq(len)*distal;
   waterLoad+=drop;
   h+=envelope*edgeRoll*u*u*roll*(1.f+curlBias*u);
   h+=.17f*drop*sinf(phase+2.31f*idx);
   x+=curlBias*.156f*drop;
  }
  return axis*y+right*x+normal*h-Y*waterLoad;
 }
 V point(int idx,float u,float v,float tooth=0)const{
  return p+shape(idx,u,v,tooth)*length;
 }
 V vein(int idx,float v)const{return point(idx,0,v);}
 V tip()const{return point(3,0,1);}
 V norm(int j,float u,float v)const{
  if(tipFall!=0){
   // Differentiate in dimensionless local coordinates. A wet glint
   // is particularly sensitive to subtracting two world positions
   // whose separation is a few micrometres at the apex.
   V sy=shape(j,u,v+.004f)-shape(j,u,v-.004f);
   V sx=shape(j,u+.015f,v)-shape(j,u-.015f,v);
   V n=cross(sx,sy);
   return n.len2()<1.e-17f?normal:n/sqrtf(n.len2());
  }
  V sy=point(j,u,v+.004f)-point(j,u,v-.004f);
  V sx=point(j,u+.015f,v)-point(j,u-.015f,v);
  V n=cross(sx,sy);
  if(n.len2()<1e-20f)return normal;
  return n.unit();
 }
 void grow(V col,uint seed,int detail,Kind k=MAPLEBLADE,V motion=O,float freedom=0,float ao=1)const{
  Mesh&g=*dest;
  RNG r(seed);
  float change=r.f(-.08f,.14f);
  V flutter=(normal*r.b()*.18f+shootSway(p, .24f))*length*freedom;
  auto delta=[&](V pnt){
   float q=(pnt-p).len()/length;
   return motion+flutter*q;
  };
  for(int i=0;i<7;i++){
   Mat m(col*V(1+change,1.f+.27f*change,1-change)*r.f(.958f,1.041f),k,phase/tau,length);
   if(detail==0){
    uint a=g.last();V q=point(i,0,.54f);
    auto pt=[&](V pos,float u,float v){g.vert(pos,normal,u,v,ao,1,delta(pos));};
    pt(p,0,0);pt(point(i,1,cut(i,1)),1,.28f);pt(point(i,1,.52f),1,.52f);
    pt(point(i,0,1),0,1);pt(point(i,-1,.54f),-1,.54f);
    pt(point(i,-1,cut(i,-1)),-1,.27f);pt(q,0,.54f);
    for(int j=0;j<6;j++)g.tri(a+j,a+(j+1)%6,a+6,m);
    continue;
   }
   int teeth=detail<2?6:abs(i-3)==3?10:abs(i-3)==2?16:21;
   int steps=detail<2?teeth:teeth*3;
   int later=detail==1?1:detail==2?2:4;
   for(int sign:{-1,1}){
    float t0=cut(i,sign),mid=(cut(i,-1)+cut(i,1))*.5f;float phaseTooth=r.a();
    uint start=g.last();
    g.vert(p,normal,0,0,.84f*ao,1,motion);
    for(int j=0;j<=steps;j++){
     float d=j/float(steps),ser=0;
     if(detail>=2&&j&&j<steps){
      float pos=(j/3+(j%3==1?.86f:j%3==2?.947f:.0f))/teeth;
      d=pos+.029f*sinf(phaseTooth+pos*15.f)*ss(0,.23f,pos)*ss(.945f,.74f,pos);
      ser=j%3==1?r.f(.003f,.011f)*(j%6<2?1.24f:.66f):j%3==2?-.002f:-.002f;
      ser+=.005f*sinf(d*34.f+phaseTooth)+.0021f*cosf(d*25.f-phaseTooth);
      if(j%3==1)d+=.024f/teeth*r.b();
     }
     uint a=g.last();
     // The two sides converge at the midrib. Emit a triangle fan
     // with one shared position instead of a zero-area final quad.
     if(tipFall!=0&&j==steps&&later==1){
      V tip=vein(i,1.f);
      g.vert(tip,norm(i,0,.954f),0,1.f,1.02f*ao,1,delta(tip));
      g.tri(a-2,a-1,a,m);
      continue;
     }
     for(int h=0;h<=later;h++){
      float u=sign*float(h)/later;
      float t=mix(mid,t0,abs(u));
      float v=mix(t,1.f,mix(j/float(steps),d,abs(u)));
      V pos=point(i,u,v,ser*abs(u));
      V n=norm(i,u*.94f,clamp(v,.004f,.989f));
      g.vert(pos,n,u,v,ao*(.88f+.14f*v),1,delta(pos));
      if(h>0){
       if(j==0)g.tri(start,a+h-1,a+h,m);
       else g.quad(a+h-2-later,a+h-1-later,a+h,a+h-1,m);
      }
     }
    }
   }
  }
 }
};
