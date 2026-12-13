#include "../src/filmpool.h"
#include "../src/waterply.h"
#include "../src/lifted.h"
#include "../src/shallowcache.h"

namespace {
using aggregate::Pool;
using pavement::Take;
using pavement::Sample;
using pavement::scale;
using pavement::saturation;
Sample record(const Pool&g,const aggregate::Surfacing*fit=nullptr){
 Sample take;
 take.time=g.time;
 auto &flight=g.flight;
 take.discharged=flight.outside;
 take.issued=flight.issued;
 take.returned=flight.returned;
 V top=g.origin+Y*g.depth;
 for(auto &q:flight.drops)take.spray.push_back({(q.x-top)*g.h,q.v,q.id,q.units});
 take.rows=min(g.ny-g.floor+1,g.depth+int(ceil(g.altitude()/g.h))+8);
 int h=take.rows,w=g.nx;
 vector<float> rim(w*w);
 for(int k=0;k<w;k++)for(int i=0;i<w;i++)rim[i+k*w]=pavement::rim(i,k,w);
 int skipped=0;
 int start=-1;
 auto &band=take.code;
 auto close=[&](){
  if(start>=0)band[start]=int(band.size())-start-1;
  start=-1;
 };
 auto skip=[&](){
  if(skipped)band.push_back(-skipped);
  skipped=0;
 };
 for(int j=0;j<h;j++){
  float calm=pavement::calm(j,g.depth);
  int rest=lround(scale*calm);
  for(int k=0;k<w;k++)for(int i=0;i<w;i++){
   float d=fit?fit->sample(g,i,j+g.floor-1,k):g.phi[g.id(i,j+g.floor-1,k)];
   d=mix(calm,clamp(d,-saturation,saturation),rim[i+k*w]);
   int q=lround(d*scale);
   if(q==rest){
    close();
    skipped++;
    if(skipped==32000)skip();
   }else{
    skip();
    if(start<0){start=int(band.size());band.push_back(0);}
    band.push_back(q);
    if(int(band.size())-start>=32001)close();
   }
  }
 }
 close();skip();
 return take;
}
int checks(){
 aggregate::Moments m;
 V n=V(.52f,1,.22f).unit(),x=ortho(n),z=cross(n,x);
 for(int i=-6;i<=6;i++)for(int j=-5;j<=5;j++){
  V p=x*(.16f*i)+z*(.16f*j)+n*.374f;
  m.add(p,1);
 }
 auto [perp,hi,mid,lo]=m.covariance();
 if(abs(dot(perp,n))<.99999||lo>1.e-5f||hi<mid||mid<.2f)return 1;
 aggregate::Ellipsoid plane;
 plane.fit(O,m,.13f);
 float tangent=abs(plane.implicit(plane.c+x*(sqrtf(hi)*1.571f)));
 float normal=abs(plane.implicit(plane.c+n*.13f));
 if(max(normal,tangent)>.000003f)return 1;
 float ortho=0,metric=0;
 for(int i=0;i<48;i++){
  V a=V(sinf(i),cosf(i*1.137f),sinf(i*.17f)).unit();
  V b=cross(a,abs(a.y)<.85f?Y:Z).unit(),c=cross(a,b);
  aggregate::Moments m;
  V offset=V(2.17f,.014f,-.39f);
  for(auto v:{a*.83f,b*.49f,c*.21f})for(float sign:{-1.f,1.f})m.add(offset+v*sign,1);
  aggregate::Ellipsoid e;
  e.fit(O,m,.071f);
  for(auto v:{a*.83f,b*.49f,c*.21f})metric=max(metric,abs(e.implicit(offset+v*(1.571f/sqrtf(3.f)))));
  for(int k=0;k<3;k++)ortho=max(ortho,abs(dot(e.axis[k],e.axis[(k+1)%3])));
 }
 printf("Ellipsoid implicit error %.7g, orthogonality error %.7g, axial and tangent residuals %.7g %.7g\n",metric,ortho,normal,tangent);
 if(ortho>2.e-6f||metric>2.e-5f)return 1;
 aggregate::Breakaway flight;
 flight.emit(V(2,3,4),Y);
 flight.emit(V(2.1f,3,4),Y*1.2f);
 flight.emit(V(2.5f,3,0),Z*.5f);
 V impulse;
 for(auto&a:flight.drops)impulse+=a.v*a.units;
 if(flight.drops.size()!=2||flight.count()!=3||(impulse-(Y*2.2f+Z*.5f)).len()>.000001f)return 1;
 V drag=aggregate::Breakaway::airborne(-Y*4,.31f)+Y*.00980665f;
 if(!(drag.y>0&&drag.y<.1f))return 1;
 Pool g(58,38,4,.375f,1.4f,V(.73f,-3.7f,.24f));
 // The absorbing boundary must preserve even tangential and odd
 // normal extension at the bed, including the FLIP reference value.
 g.scatter();
 int ghost=0;
 g.cells([&](int a){
  for(auto&v:g.velocity){v[a].u=.224f;v[a].previous=-.347f;}
 });
 g.extendFloor();g.absorb();
 g.bottom([&](int a){
  if(g.taper[a]>=1.f)return;
  for(int axis:{0,2}){
   auto v=g.velocity[axis].data();
   if(v[a].u!=v[a-g.nx].u||v[a].previous!=v[a-g.nx].previous)ghost++;
  }
  auto v=g.velocity[1].data();
  if(v[a].u!=0||v[a+g.nx].u!=-v[a-g.nx].u||v[a+g.nx].previous!=-v[a-g.nx].previous)ghost++;
 });
 printf("Absorbing layer ghost mismatches %d\n",ghost);
 if(ghost)return 1;
 float start=g.inventory(),err=0;
 for(int k=1;k<=7;k++){
  g.evolve(.18f*k);g.scatter();g.resurface();
  err=max(err,abs(start-g.inventory()));
  auto step=record(g);
  vector<float> buf(g.nx*g.nz*step.rows);
  step.decode(buf.data(),g.nx,g.depth,1);
  for(float d:buf)if(!std::isfinite(d)||abs(d)>7.f)return 1;
 }
 printf("Sheet normal alignment %.8f, drag %.6f mm/ms^2, %.5f uL, maximum marker drift %.6g uL\n",abs(dot(perp,n)),drag.y,start,err);
 return err>.0001f;
}
// Optional geometry witness, independent of either reconstruction.
// Export the original liquid markers at least half a cell above still
// water. Spray moved to the ballistic solver is in the regular archive.
void exportMarkers(const Pool&g,const string&directory,int sample){
 if(directory.empty())return;
 V origin=g.origin+Y*g.depth;
 vector<waterply::Row> data;
 data.reserve(21000);
 for(const auto&m:g.points){
  if(m.x.y<origin.y+.5f)continue;
  V a=(m.x-origin)*g.h;
  data.push_back({a.x,a.y,a.z,m.v.x,m.v.y,m.v.z});
 }
 waterply::save(waterply::filename(directory,"raised",sample),g.time,g.h,data);
}
int calculate(const string&path,int w,int y,int depth,float h,float r,float speed,float end,bool draft,bool stencil,const string&comparison,const string&markers){
 if(!(w>=50&&w<=300&&y>=depth+24&&y<=270&&w*w*y<13800000&&depth>=3&&depth<=40&&h>=.095f&&h<=.46f&&r>.59f&&r<2.4f&&speed>1.2f&&speed<8.f&&end>.09f&&end<120.f))
  throw std::runtime_error("Parameters exceed puddle domain limits");
 if(!markers.empty()&&!std::filesystem::create_directory(markers))
  throw std::runtime_error("Choose a new directory for --markers");
 V impact(.36f,-speed,.193f);
 Pool g(w,y,depth,h,r,impact);
 Take archive;
 archive.h=h;archive.depth=depth;archive.radius=r;archive.width=w;
 archive.velocity=impact;archive.initial=g.inventory();
 archive.center=V(-.164f,.86f+r*.931f,.137f);
 vector<float> schedule;
 float ms=0.f;
 while(ms<end-1.e-5f){
  schedule.push_back(ms);
  float dt=ms<1.21f?.055f:ms<7.31f?.113f:ms<20.1f?.192f:.256f;
  if(draft)dt*=1.46f;
  ms+=dt;
 }
 schedule.push_back(end);
 string tmp=path+".building";
 std::ofstream control;
 if(!comparison.empty()){
  if(stencil||path==comparison||tmp==comparison||path==comparison+".building")
   throw std::runtime_error("Use distinct files and the default ellipsoid surface for --compare");
  control.open(comparison+".building",std::ios::binary);
  if(!control)throw std::runtime_error("Cannot create diagnostic field");
  archive.header(control,int(schedule.size()));
 }
 std::ofstream out(tmp,std::ios::binary);
 archive.header(out,int(schedule.size()));
 fprintf(stderr,"Grid %d %d %d %.5f mm h, D0 %.5f mm, U0 %.5f m/s, We %.4f, %zu particles, %.5f uL deposited\n",w,y,depth,h,r*2,speed,2*r*sq(speed)*g.material.density/g.material.tension,g.points.size(),g.inventory());
 aggregate::Surfacing fit;
 double start=secs();
 float defect=0,volume=0,extreme=0;
 for(int i=0;i<int(schedule.size());i++){
  float t=schedule[i];
  g.evolve(t);g.scatter();g.resurface();
  exportMarkers(g,markers,i);
  if(!stencil){fit.build(g);aggregate::Lifted{}.match(g,fit);}
  auto s=record(g,stencil?nullptr:&fit);
  s.save(out);
  // Both encodings use the identical in-memory particle and spray state.
  if(!comparison.empty()){
   record(g).save(control);
   if(i%4==0)control.flush();
   if(!control)throw std::runtime_error("Cannot write diagnostic field");
  }
  defect=max(defect,g.stats.pressureResidual);
  volume=max(volume,abs(archive.initial-g.inventory()));
  extreme=max(extreme,g.altitude());
  if(i%4==0||i+1==int(schedule.size())){
   out.flush();
   fprintf(stderr,"sample %3d/%d t=%7.4f ms step %4d v=%.3f m/s y=%.3f spray=%.3f (%zu/%d/%d/%d), %.5f uL, pressure %.7f, patch %zu, %lld kB, %.1fs\n",
    i+1,int(schedule.size()),g.time,g.steps,g.stats.maxSpeed,g.altitude(),g.flight.peak,s.spray.size(),s.issued,s.returned,s.discharged,s.freeVolume(h),g.stats.pressureResidual,g.film.changed.size(),(long long)out.tellp()/1024,secs()-start);
  }
  if(!(g.stats.maxSpeed<24&&volume<1.e-4f&&std::isfinite(g.stats.pressureResidual)&&defect<.05f))throw std::runtime_error("Impact diverged");
 }
 out.close();
 if(!comparison.empty()){
  control.close();
  Take ref;ref.read(comparison+".building");
  if(ref.steps.size()!=schedule.size()||ref.width!=w||std::rename((comparison+".building").c_str(),comparison.c_str())!=0)
   throw std::runtime_error("Cannot save diagnostic field");
 }
 Take check;
 check.read(tmp);
 if(check.steps.size()!=schedule.size()||check.width!=w)throw std::runtime_error("Puddle cache did not round-trip");
 if(std::rename(tmp.c_str(),path.c_str())!=0)throw std::runtime_error("Cannot install puddle cache");
 fprintf(stderr,"Puddle ready, %d substeps, liquid error %.9f uL, peak relative pressure residual %.6g, crest %.4f mm\n",g.steps,volume,defect,extreme);
 return 0;
}
}
int main(int argc,char**argv){
 try{
  if(argc==2&&string(argv[1])=="--test")return checks();
  if(argc<2){fprintf(stderr,"puddle FILE [--draft] [--stencil | --compare FILE] [--markers NEW_DIRECTORY] [--grid WIDTH HEIGHT LAYERS PITCH] [--radius R] [--speed U] [--until MS]\n");return 2;}
  bool draft=false,stencil=false;
  string comparison,markers;
  int w=0,y=0,d=0;
  float h=0,r=1.58f,speed=4.19f,last=46.28f;
  for(int i=2;i<argc;i++){
   string a=argv[i];
   if(a=="--draft")draft=true;
   else if(a=="--stencil")stencil=true;
   else if(a=="--compare"&&i+1<argc)comparison=argv[++i];
   else if(a=="--markers"&&i+1<argc)markers=argv[++i];
   else if(a=="--grid"&&i+4<argc){w=atoi(argv[++i]);y=atoi(argv[++i]);d=atoi(argv[++i]);h=atof(argv[++i]);}
   else if(a=="--radius"&&i+1<argc)r=atof(argv[++i]);
   else if(a=="--speed"&&i+1<argc)speed=atof(argv[++i]);
   else if(a=="--until"&&i+1<argc)last=atof(argv[++i]);
   else throw std::runtime_error("Unknown puddle option");
  }
  if(w==0){
   w=draft?132:200;
   y=draft?98:138;
   d=draft?8:11;
   h=draft?.289f:.211f;
  }
  return calculate(argv[1],w,y,d,h,r,speed,last,draft,stencil,comparison,markers);
 }catch(const std::exception&e){fprintf(stderr,"puddle: %s\n",e.what());return 1;}
}
