#pragma once
#include "season.h"
#include "thaw.h"
#include "cryosoil.h"
#include "icegrain.h"
#include "snowmass.h"
// Snow is lit with skylight, an occluded diffuse lobe, a cool returning
// lobe from the surrounding banks, and very sparse ice-crystal reflections.
inline V snowLight(const Surf&s,V d,float dist){
 V p=s.p,n=s.n;
 float px=dist/cam.focal;
 bool roof=s.a==2.f,wood=s.a==3.f,hedge=s.a==4.f;
 float scale=roof?.81f:1.07f;
 Lookup powder=tex(POWDER,p.x*scale+.24f*p.y,p.z*scale+.41f*p.y,scale*px);
 V b=bumped(n,abs(n.y)>.56f?X:Y,powder.n,roof?.113f:.306f);
 float fleck=ss(.28f,.76f,fb3(p*.93f)+.31f*(nn(p*3.79f)-.51f));
 float open=ss(.02f,.87f,s.ao);
 float lift=sat(.31f+.69f*b.y);
 float key=fastSun(p+n*.024f);
 float shade=ss(.18f,.91f,sat(dot(b,cfg.sun))*key);
 float high=ss(.13f,.84f,p.y);
 auto field=air.get(p+n*.16f+Y*.21f);
 float skylight=ss(.03f,.52f,field.open);
 float cloud=.12f+.43f*skylight+.46f*open;
 V tint=mix(V(.059f,.093f,.228f),V(.428f,.548f,.87f),cloud*lift);
  if(!wood){
   float occl=0.f;
   float step=cfg.shot==21?.081f:.041f;
   // Soft occlusion under overhanging branches, in metres rather than pixels.
   float visibility=cfg.shot==21?winterAperture(p):1.f;
   for(int k=0;k<14;k++){
    float u=sqrtf((k+.5f)/14);
    float a=k*2.399963f;
    V d=(sunMap.h*cosf(a)+sunMap.v*sinf(a))*(u*step/sunMap.scale);
    occl+=winterPenumbra(p+n*.043f+d,visibility,.113f);
   }
   shade=mix(shade,ss(.084f,.914f,occl/14.f),.72f);
   // Outward-facing ground still receives light from the diffuse
   // sky between branches even when the solar disk is hidden.
   if(cfg.shot==22)shade=mix(shade,ss(.167f,.913f,field.key+.33f*field.open),.49f);
  }
 tint+=V(.21f,.34f,.48f)*(.23f+.41f*fleck)*(.17f+.78f*open)*(.33f+.67f*lift);
 tint+=V(.986f,.958f,.93f)*cfg.sunshine*(.52f+.54f*lift)*shade;
 if(roof){
   // Light that returns through the finite slab sees the folded metal.
   // The shallow, denser side of the hip has a blue transmitted edge.
   float thin=ss(.107f,.027f,s.u);
   float wet=sat(.07f+.32f*s.v+.417f*thin);
   auto layer=snowmass::layer(max(.011f,s.u),wet,s.v,.016f+.017f*thin);
   V base=snowmass::backed(layer,V(.061f,.109f,.117f));
   V broad=(n*.76f+b*.24f).unit();
   float facing=ss(-.269f,.285f,dot(broad,cfg.sun.flat().unit()));
   float top=ss(-.29f,.797f,broad.y);
   float key=sat(dot(cfg.sun,broad));
   float fill=.283f+.481f*cloud+.217f*top;
   float secure=ss(.08f,.71f,facing+.131f*field.open);
   V ambient=mix(V(.391f,.518f,.741f),V(.711f,.787f,.879f),facing);
   V direct=V(.973f,.886f,.801f)*cfg.sunshine*key*shade*(.436f+.353f*secure);
   float edge=ss(.071f,.016f,s.u);
   tint=base*(ambient*fill+direct)*(.933f-.171f*edge);
   tint*=mix(V(.946f,.993f,1.089f),V(.978f,1.f,1.047f),facing);
   tint+=V(.04f,.066f,.117f)*(.17f+.76f*thin);
  }
 if(wood)tint*=V(.48f,.536f,.621f);
 if(hedge)tint*=V(.67f,.709f,.84f)*(.66f+.38f*fleck);
 float cardinal=ss(.18f,.97f,dot(b,V(.48f,.7f,-.34f).unit()));
 V glow=V(.143f,.162f,.204f)*cardinal*(.14f+.67f*open);
 float grain=powder.col.lum();
 float patina=nn(p*138.f);
 float sparkle=ss(.91f,.98f,volume(p*257.f)+.177f*(patina-.43f));
 float ice=sat(dot(reflect(d,b),cfg.sun));
 V c=tint*(.68f+.31f*grain+.04f*patina)*(.81f+.19f*powder.ao)+glow;
 if(s.a==1){
  V local=shrineFrame.local(p);
  float dist=max(abs(local.x),abs(local.z));
  float shelter=ss(2.91f,1.61f,dist+.41f*(fleck-.56f));
  V soft=V(.378f,.479f,.69f)*(.87f+.19f*fleck);
  c=mix(c,soft,.52f*shelter);
  float enclosure=ss(.18f,.91f,s.ao+.09f*fleck);
  c+=V(.091f,.087f,.12f)*(.612f+.37f*fleck)*enclosure;
  float hollow=ss(.59f,.89f,fb3(p*.318f)+.31f*fleck);
  c*=V(.884f,.911f,1.036f)+V(.152f,.145f,.079f)*hollow;
  if(cfg.shot==22){
   float grain=nn(p*186.f);
   float scattering=fb3(p*38.19f)+.36f*(grain-.5f);
   float detail=ss(.01f,.00066f,px);
   c*=(.746f+.141f*enclosure)*(1+detail*(.254f*(scattering-.52f)+.156f*(grain-.474f)));
   c+=V(.31f,.39f,.47f)*ss(.923f,1.06f,scattering)*detail;
  }
  c*=1.f-.076f*ss(1.83f,1.63f,dist);
  if(cfg.shot==21){
    float broad=ss(.169f,.863f,field.open+.314f*shade);
    float edge=ss(.417f,.023f,p.y);
    float thaw=ss(.179f,.978f,fb3(p*4.67f)+.349f*(grain-.5f));
    c*=V(.664f,.768f,.887f)+V(.237f,.147f,.049f)*broad;
    c+=V(.041f,.048f,.064f)*ss(.706f,.041f,shade);
    c=mix(c,V(c.lum()),.143f);
    c*=mix(V(1),V(.517f,.581f,.657f),edge*(.329f+.717f*thaw));
  }
 }
 c+=V(.79f,.87f,.98f)*sparkle*(.031f+.39f*pow8(ice))*ss(.013f,.0021f,px);
 c*=.901f+.128f*fleck;
 if(s.a==5.f)c*=.371f+.61f*s.b;
 if(hedge){
  float shade=ss(-.81f,.74f,n.y);
  float reflected=ss(-.36f,.81f,b.y+.26f*(grain-.41f));
  c*=V(.843f,.909f,.997f)*(.54f+.79f*shade+.287f*open);
  c+=V(.156f,.234f,.331f)*reflected*(.46f+.23f*grain+.462f*shade);
  c+=V(.024f,.047f,.083f)*(.31f+open*(1-shade));
  float fleck=ss(.311f,.817f,fb3(p*17.74f)+.23f*(grain-.47f));
  float thin=(1-s.u)*(.457f+.561f*fleck);
  float ear=ss(.67f,-.13f,n.y);
  c*=mix(V(1),V(.51f,.591f,.678f),thin*.743f+ear*.214f);
  c*=.83f+.209f*fleck+.123f*shade;
  c+=V(.031f,.043f,.049f)*thin;
  // Snow in the understory sees a broad, occluded sky and warm
  // light scattered back from the floor. Avoid deep cobalt undersides.
  float edge=ss(.501f,-.47f,n.y);
  float crumbs=ss(.59f,.847f,nn(p*98.39f)+.236f*(grain-.49f))*ss(.016f,.004f,px);
  c=mix(c,V(c.lum()),.19f+.267f*edge);
  c*=V(.833f,.816f,.789f)*(.917f+.199f*fleck-.116f*edge);
  c+=V(.091f,.113f,.141f)*(.21f+.636f*edge+.73f*crumbs)*(.432f+.661f*open);
 }
 if(s.a==1){
  c=cryosoil::scatter(s,d,c,px,grain,open);
  if(cfg.shot==22){
   float wet=sat(s.u+.816f*ss(.063f,.013f,s.v));
   c=icegrain::scattering(c,p,d,n,b,cfg.sun,shade,skylight,px,wet);
   float pressed=sat(s.u);
   float cover=ss(.841f,.064f,dist/cam.focal*96.f);
   float chroma=.267f+.293f*pressed;
   c=mix(c,V(c.lum()),chroma)*V(1.193f,1.129f,.957f);
   c*=1.f-.061f*cover;
   c+=V(.059f,.057f,.063f)*pressed*ss(.41f,.891f,n.y);
  }
 }
 if(s.a==7.f){
  // A thin canopy deposit rests directly on a dark green backing.
  // The top gathers sky while the lips remain translucent and blue.
  float broad=ss(-.593f,.784f,n.y);
  float carried=ss(.006f,.61f,s.u);
  auto layer=snowmass::layer(.008f+.058f*carried,.249f,.217f,.021f);
  V substrate=V(.036f,.078f,.059f);
  V ice=snowmass::backed(layer,substrate);
  float angle=sat(dot(b,cfg.sun));
  V light=V(.091f,.144f,.253f)*(.31f+.681f*open);
  light+=V(.367f,.498f,.676f)*broad*(.213f+.511f*skylight+.283f*fleck);
  light+=V(.871f,.844f,.803f)*cfg.sunshine*angle*shade*.573f;
  float free=ss(-.32f,.731f,dot(n,V(-.79f,.43f,-.13f)));
  float tile=fb3(p*8.67f);
  c=mix(c*.584f,ice*light,.834f)*(.731f+.177f*grain+.227f*free+.197f*(tile-.39f));
 }
 if(s.a==6.f){
  float cap=ss(-.54f,.971f,n.y);
  float exposed=ss(-.71f,.714f,dot(n,V(-.681f,.647f,.351f)));
  // A clod and its powder substrate exchange diffuse light.
  // Keep the short-path contribution near neutral at the contact.
  V loose=V(.614f,.678f,.747f)*(.51f+.33f*cap+.279f*exposed+.18f*skylight);
  c=mix(c,loose,.587f)*(.927f+.119f*grain)*(1-.243f*s.b);
  c+=V(.242f,.301f,.411f)*icegrain::facets(p,n,d,V(-.671f,.621f,.47f).unit(),px,s.b);
 }
 return c;
}
inline V winterSurface(const Surf&s,V d,float dist,int depth){
 if(s.k==SNOW)return snowLight(s,d,dist);
 V p=s.p,n=s.n;
 float ao=s.ao,sun=s.sun<0?fastSun(p):s.sun;
 if(cfg.shot==22&&(s.k==TILE||s.k==CAST||s.k==QUARTZ)){
  V q=shrineFrame.local(p);
  if(max(abs(q.x),abs(q.z))<azumaya::plan().plinth+.011f && q.y>=-.65f && q.y<.93f){
   float px=dist/cam.focal*min(4.f,1.f/(.24f+abs(dot(n,d))));
   return quarry::lit(s,d,px,depth);
  }
 }
 if(s.k==DUFF&&s.b<.29f){
  float details=ss(.0063f,.0007f,dist/cam.focal);
  float line=ss(.173f,.027f,abs(s.u));
  float vein=ss(.189f,.034f,abs(frac(10.63f*s.v-.719f*abs(s.u))-.5f));
  float texture=fb3(p*217.f)+.137f*volume(p*671.f);
  float dark=ss(.489f,.029f,texture);
  V albedo=s.color*(.534f+.41f*texture+.154f*ss(.21f,.81f,n.y));
  if(s.b<.1f)albedo*=1.f+details*(.573f*line+.219f*vein);
  V incident=V(.814f,.896f,1.04f)*(.576f+.39f*ss(-.461f,.71f,n.y)+.31f*ao);
  float f=.038f+.923f*pow5(1-sat(dot(n,-d)));
  V spec=V(.317f,.462f,.611f)*f*(.37f+.33f*texture+.18f*ao);
  return albedo*incident*(1-.419f*dark)+spec;
 }
 bool limb=s.k==BARK||s.k==TWIG||s.k==BRANCH;
 bool leaf=s.k==LEAF||s.k==CANOPY||s.k==ENVLEAF||s.k==SMALLLEAF||s.k==CLUSTER||s.k==NEEDLE||s.k==FROND||s.k==GRASS;
 if(s.k==ROCKSCAN)return weathering::coldBank(s,d,dist/cam.focal,sun);
 bool stone=s.k==ROCKSCAN||s.k==STONE||s.k==CAST;
 bool earth=s.k==EARTH;
 if(earth){
  V q=shrineFrame.local(p);
  float r=max(abs(q.x),abs(q.z));
  if(r<3.371f)return cryosoil::soil(p,n,d,dist/cam.focal,ao,sun);
 }
 if(leaf||limb||stone||earth){
  float noise=fb3(p*3.17f);
  float texture=nn(p*18.23f);
  float fine=nn(p*78.12f);
  float o=ss(.01f,.73f,ao);
  float contour=ss(-.43f,.94f,n.y);
  float direct=ss(-.1f,.87f,dot(n,cfg.sun))*sun;
  float facing=abs(dot(n,d));
  float high=ss(.21f,1.46f,p.y);
  float bundle=ss(.21f,.69f,fb3(p*.99f)+.21f*(noise-.45f));
  float light=.21f+.61f*o+.31f*direct;
  V base;
  if(leaf){
   V hue=mix(V(.0019f,.013f,.034f),V(.013f,.047f,.078f),bundle);
   base=hue*(.86f+.42f*texture+.17f*noise)*(light+.021f+.53f*contour);
   if(s.k==NEEDLE)base*=.79f;
  }else if(limb){
   Lookup t=tex(s.a>.18f?ZELKOVA:MAPLE,s.u*.59f,s.v*.64f,dist/cam.focal);
   float grain=t.col.lum();
   base=V(.053f,.043f,.061f)*(.29f+grain*1.67f)*(.38f+light)*(.57f+.57f*contour);
   if(s.k==TWIG||s.a<.034f)base*=.61f;
   base+=V(.018f,.034f,.068f)*ss(.19f,.0f,facing)*(.27f+.68f*o);
  }else{
   base=V(.073f,.093f,.123f)*(.79f+.57f*noise)*(.51f+.54f*o+.21f*direct);
   if(earth)base*=V(1.17f,.99f,.74f);
  }
  float cover=leaf?.67f:limb?.35f:.49f;
  if(earth)cover=.783f;
  float up=ss(1.24f-cover,1.58f-cover,n.y+.35f*(texture-.51f)+.19f*(fine-.49f)+.41f*(noise-.51f));
  float fresh=up*(.71f+.29f*o)*ss(.26f,.65f,texture*.33f+bundle*.37f+.37f*ao+.13f*noise);
  if(earth){
   V q=shrineFrame.local(p);
   float eave=max(abs(q.x),abs(q.z));
   fresh=max(fresh,.867f*ss(1.958f,2.638f,eave));
    fresh*=cfg.shot==21?snowmass::fringe(p):ss(.049f,.19f,p.y);
  }
  if(stone)fresh*=cfg.shot==21?snowmass::fringe(p):ss(.061f,.23f,p.y);
  V snow=mix(V(.103f,.154f,.238f),V(.49f,.623f,.842f),.67f*o+.13f*bundle+.16f*direct);
  snow+=V(.51f,.52f,.59f)*direct*.54f;
  if(leaf){
    float shelter=ss(.181f,.734f,noise+.362f*(bundle-.48f));
    fresh*=cfg.shot==22?.267f*shelter:.317f*shelter;
    snow*=.746f;
    base*=V(1.38f,1.279f,.867f);
    base+=V(.041f,.054f,.033f)*(.22f+.612f*contour)*texture*o;
   }
  if(s.k==CANOPY){
    float pitch=dist/cam.focal;
    float tip=ss(.079f,.91f,s.v);
    float young=ss(.137f,.92f,frac(s.a));
    float angle=ss(-.421f,.879f,dot(n,V(.477f,.79f,-.317f)));
    float side=ss(.317f,.934f,abs(s.u));
    float detail=ss(.025f,.0037f,pitch);
    float rib=ss(.124f,.023f,abs(s.u))*detail;
    float channel=ss(.004f,.074f,abs(frac(s.v*8.9f-.487f*abs(s.u))-.5f));
    float feather=(1-channel)*detail*ss(.058f,.541f,abs(s.u))*ss(.971f,.541f,abs(s.u));
    float cloud=ss(.19f,.86f,.637f*bundle+.397f*noise+.127f*texture);
    V live=mix(V(.009f,.032f,.026f),V(.031f,.086f,.067f),young);
    V older=mix(V(.017f,.031f,.039f),V(.062f,.084f,.049f),young);
    V tissue=mix(older,live,ss(.041f,.397f,frac(s.a)));
    V edge=V(.104f,.087f,.043f)*(.18f+.74f*young);
    tissue=mix(tissue,edge,ss(.903f,.987f,s.v)*ss(.367f,.913f,texture));
    float sky=ss(-.211f,.813f,reflect(d,n).y);
    V illumination=V(.593f,.783f,.919f)*(.167f+.571f*o+.348f*cloud)+
                   V(.661f,.704f,.654f)*(.096f+.631f*angle+.84f*direct);
    float wax=(.026f+.247f*pow5(1-facing))*(.123f+.9f*sky)*(.417f+.544f*o);
    base=tissue*illumination*(.726f+.29f*tip+.167f*texture+.713f*rib+.253f*feather);
    base+=V(.319f,.497f,.669f)*wax+V(.006f,.009f,.013f)*(.21f+.89f*tip);
    base+=V(.036f,.051f,.021f)*detail*(.347f*side+.69f*direct)*o;
    fresh*=.36f+.627f*ss(.087f,.73f,n.y);
    if(cfg.shot==21){
      float rim=ss(.467f,.893f,n.y)*ss(.169f,.71f,o);
      float drift=ss(.437f,.76f,noise+.17f*texture+.141f*(bundle-.381f));
      fresh+=rim*drift*(.157f+.173f*tip);
      base*=V(.837f,.913f,.914f);
    }
  }
  if(sasa::leaf(s)){
    float pitch=dist/cam.focal;
    V tissue=sasa::pigment(s,pitch);
    float heel=ss(.07f,.619f,s.v);
    float vein=ss(.081f+pitch*7.f,.013f,abs(s.u))*ss(.012f,.003f,pitch);
    float tip=ss(.747f,.967f,s.v+.123f*(texture-.54f))*ss(.41f,.92f,frac(s.a));
    float edge=ss(.68f,.98f,abs(s.u));
    float reflected=ss(-.177f,.884f,reflect(d,n).y);
    float turn=ss(-.61f,.831f,dot(n,V(-.33f,.851f,-.564f)));
    float sheen=(.029f+.316f*pow5(1-facing))*(.264f+.742f*reflected)*(.371f+.631f*o);
    tissue=mix(tissue,V(.143f,.104f,.041f),.83f*tip+.207f*edge);
    V diffuse=tissue*V(.537f,.627f,.643f)*(.63f+.42f*heel+.292f*vein);
    base=diffuse*(.143f+.512f*light+.493f*turn+.201f*direct)+V(.391f,.561f,.736f)*sheen;
    base+=V(.011f,.028f,.046f)*(.387f+.731f*reflected)*(.487f+.623f*o);
    float frost=ss(.673f,.913f,nn(p*79.31f)+.331f*texture-.327f*s.v);
    fresh=(.091f+.431f*frost)*ss(.653f,.931f,n.y)*sasa::load(p);
  }
  V color=mix(base,snow,sat(fresh))+V(.0021f,.0043f,.011f);
  if(limb&&(s.a>.023f||s.k==BARK)){
   float scar=fb3(p*2.41f);
   float ridge=ss(.29f,.83f,fb(s.u*27.36f+scar,s.v*1.13f)+.159f*(texture-.37f));
   float pale=ss(.654f,.934f,nn(s.u*43.f+2.67f*scar,s.v*4.741f)+.147f*ridge+.218f*(fine-.41f));
   float snowLine=ss(.37f,.91f,n.x*.21f+n.y*.69f-n.z*.47f+ridge*.33f+noise*.17f);
   float radius=s.a>0?s.a:.341f;
   float phase=s.b*.314f;
   float cut=clamp(radius*tau,.21f,3.47f);
   float u=s.u*cut+phase+.069f*(scar-.5f);
   float scale=dist/cam.focal;
   auto plate=tex(radius>.133f?ZELKOVA:MAPLE,u*.687f,s.v*.649f+phase,scale*.716f);
   V b=bumped(n,Y,plate.n,.53f);
   float powder=sat(fresh+.241f*pale*snowLine);
   float form=ss(-.836f,.739f,dot(b,V(-.437f,.681f,-.527f)));
   float bark=ss(.179f,.849f,plate.col.lum()+.19f*(ridge-.51f));
   float fissure=ss(.647f,.871f,nn(u*37.73f+1.43f*scar,s.v*2.941f)+.293f*(fine-.47f));
   float lichens=ss(.616f,.919f,fb3(p*6.817f)+.231f*ridge+.163f*(texture-.46f));
   V woody=mix(V(.043f,.031f,.029f),V(.156f,.129f,.096f),bark);
   woody=mix(woody,V(.071f,.127f,.073f),.63f*lichens);
   woody*=V(.643f,.837f,1.27f)*(.367f+o*.567f+.439f*form+.27f*direct);
   woody*=.824f+.267f*ridge-.371f*fissure;
   woody+=V(.099f,.146f,.187f)*pow5(1-sat(facing))*(.191f+.431f*form);
   color=mix(woody,snow,powder*.874f);
   if(s.k==BARK&&s.a< -2.f){
    auto cortex=oldTree::cortex(s,scale);
    float form=ss(-.829f,.863f,dot(cortex.n,V(.47f,.617f,-.663f)));
    color=mix(color,cortex.color*V(1.16f,1.839f,2.313f)*(.414f+.786f*form),.49f);
   }
  }
  return color;
 }
 // The same sawn face is visible in July and January. Cool diffuse
 // return comes from the snow blanket, especially on the underside of
 // the bench, while sheltered vertical faces still show warm latewood.
 if(cfg.shot==22&&(s.k==POST||s.k==WOOD||s.k==SEAT||s.k==ENDGRAIN||s.k==HEARTWOOD)){
  if(auto* piece=hinoki::find(s.landFace)){
   auto mat=hinoki::wood(*piece,p,s.n,dist/cam.focal,d);
   V normal=mat.normal;
   V look=reflect(d,normal);
   float side=ss(-.96f,.914f,dot(normal,V(.54f,.21f,-.82f)));
   float opening=ss(.1f,.881f,dot(look,V(.72f,.13f,-.68f)));
   float sky=ss(.14f,.937f,normal.y);
   float facing=sat(-dot(normal,d));
   float clearance=ss(.017f,.783f,s.ao);
   auto field=hinoki::sample(*piece,p,normal);
   bool plank=piece->role==hinoki::Cut::Floor||piece->role==hinoki::Cut::Back;
   auto edge=plank?hemifield::edges(*piece,p,n,look,mat.rough):hemifield::SideLight{};
   float gain=clamp(1.f+.73f*dot(field.moment,normal-n)/max(.001f,field.total().lum()),.52f,1.54f);
   V key=mix(field.total(),edge.field.irradiance,edge.part)*gain;
   float sunlit=sun*cfg.sunshine*sat(dot(normal,cfg.sun));
   V directional=V(1.26f,1.347f,1.51f)*sunlit;
   auto role=piece->role;
   bool structure=role==hinoki::Cut::Rafter||role==hinoki::Cut::Stringer||
              role==hinoki::Cut::Ceiling||role==hinoki::Cut::Hub;
   bool leg=role==hinoki::Cut::Support;
   bool seat=role==hinoki::Cut::Back||role==hinoki::Cut::Floor;
   // Diffuse return from the cool snow, tinted by the members already
   // met by the light path. Preserve the warm, dry underside of the roof.
   float bounceScale=structure?1.544f:leg?3.172f:seat?3.346f:3.68f;
   V tint=structure?V(1.173f,1.091f,.97f):V(1.16f,1.085f,.968f);
   V returning=key*tint*bounceScale;
   V q=shrineFrame.local(p);
   float fromBank=ss(-.819f,1.347f,q.x);
   float under=ss(1.913f,.524f,q.y);
   float openFace=ss(-.347f,.843f,dot(normal,shrineFrame.x-.27f*shrineFrame.z));
   float clear=ss(.017f,.54f,s.ao);
   float lip=ss(.861f,1.611f,max(abs(q.x),abs(q.z)));
   // Diffuse spill from outside the finite interreflection domain.
   // Keep a warm bias under the eave where wood is the last bounce.
   V bankSky=V(.159f,.189f,.218f)*(.21f+.79f*lip)*(.18f+.82f*clear)*(.25f+.75f*under);
   returning+=bankSky*(.216f+.641f*openFace+.283f*fromBank);
   if(structure){
      float bounce=.31f+.34f*ss(-1.17f,1.17f,q.x)+.36f*ss(.83f,-1.37f,q.z);
      returning*=V(1.125f,1.059f,.959f)*(.79f+.59f*bounce);
   }
   if(leg||role==hinoki::Cut::Column){
       returning+=bankSky*(.29f+.67f*openFace);
   }
   float occlusion=.71f+.28f*clearance;
   V body=mat.albedo*(returning+directional)*occlusion;
   float F=mat.finish.spec(facing);
   V bend=mix(field.moment,edge.field.first,edge.part)/max(.002f,key.lum());
   float bright=ss(-.356f,.913f,dot(look,bend));
   float lateral=ss(.14f,.91f,opening+.091f*side);
   float fiber=hinoki::core(dot((bend-d).unit(),mat.fibre)/(.187f+.319f*mat.rough));
   float polished=.361f+.66f*bright+.29f*fiber+.501f*lateral;
   V spec=key*F*polished*(1.33f-.583f*mat.rough);
   if(role==hinoki::Cut::Back){
    float bright=ss(-.57f,1.4f,shrineFrame.local(p).x);
    body*=V(1.894f,1.917f,2.037f)*(1.063f+.301f*bright);
   }
   if(role==hinoki::Cut::Floor){
    float outer=ss(-.87f,1.41f,shrineFrame.local(p).x);
    body*=V(1.379f,1.394f,1.337f)*(.886f+1.681f*outer)*(1.f-.421f*edge.part);
    float openRim=ss(-1.35f,.84f,q.x)*ss(-.137f,.816f,q.z);
    body+=mat.albedo*V(.071f,.083f,.109f)*openRim;
    body+=mat.albedo*V(.043f,.067f,.091f)*ss(.069f,.751f,-look.y);
   }
   if(role==hinoki::Cut::Arm)body*=V(2.161f,2.343f,2.567f)*(.887f+.422f*fromBank);
   if(leg||role==hinoki::Cut::Column)body*=V(1.216f,1.238f,1.18f);
   if(structure)body*=V(.884f,.923f,1.014f);
   if(seat && hemifield::active()){
    int receiver=1+int(piece-hinoki::schedule.data());
    auto sky=hemifield::at(receiver,p,look,mat.rough);
    float weight=sat(.47f+.32f*mat.film);
    V angular=mix(sky.specular,edge.field.specular,edge.part);
    spec=mix(spec,angular*F*(1.618f+.491f*mat.film),weight);
   }
   V c=body*(1-F)+spec;
   c+=mat.albedo*V(.041f,.057f,.087f)*(.29f+.71f*clearance);
   return c*(.181f+.821f*mat.occlusion)+V(.003f,.005f,.009f);
  }
 }
 if(metalwork::fitted(s))return metalwork::reflected(s,d,dist/cam.focal,depth);
 if(cfg.shot==22&&(s.k==METAL||s.k==BRASS||s.k==COPPER)){
  V q=shrineFrame.local(p);
  if(s.k==METAL&&s.b==.7631f){
    float rust=ss(.41f,.9f,nn(p*311.73f)+.119f*nn(p*107.1f));
    V patina=mix(V(.414f,.411f,.381f),V(.16f,.136f,.121f),rust);
    float facing=sat(-dot(n,d));
    float sheen=pow8(sat(dot(reflect(d,n),V(.398f,.717f,-.557f))));
    return patina*(.53f+.39f*ss(-.718f,1.27f,q.x))+
           V(.302f,.361f,.447f)*(.227f*pow5(1-facing)+.59f*sheen);
  }
  if(q.y>1.73f&&max(abs(q.x),abs(q.z))<2.36f){
   float facing=sat(-dot(n,d));
   V echo=reflect(d,n);
   float open=ss(-.351f,.521f,-echo.y);
   float bright=ss(.24f,.81f,dot(echo,V(.57f,-.31f,-.75f)));
   float grain=fb3(p*14.1f)+.44f*(nn(p*128.f)-.5f);
   V surface=s.k==BRASS?V(.236f,.132f,.06f):V(.045f,.052f,.053f);
   V c=surface*(.361f+.344f*grain+.214f*open);
   c+=V(.143f,.178f,.231f)*(.22f+.33f*open+.36f*bright)*(.37f+.811f*pow5(1-facing));
   return c*(.49f+.51f*ss(.008f,.49f,ao));
  }
 }
 V base=surfaceGarden(s,d,dist,depth);
 V cold=mix(V(base.lum()),base,.72f)*V(.746f,.84f,1.09f);
 if(s.k==POST||s.k==WOOD||s.k==SEAT||s.k==ENDGRAIN)cold*=V(.79f,.806f,.781f);
 if(s.k==TILE)cold+=V(.074f,.128f,.173f)*ss(.14f,.76f,ao);
 return cold+V(.004f,.011f,.028f)*(.16f+.83f*ao);
}
