#pragma once
#include "acerframe.h"
#include "interface.h"
#include "skypatches.h"
namespace momiji {
// A source of finite angular radius seen through the wax and the
// rain film. Use two roughnesses. The wide response belongs to wax,
// the narrow one to a connected pool on a lobe.
inline float wetLayer(V n,V eye,V source,float rough,float wetness){
 V half=(source+eye).unit();
 float nH=sat(abs(dot(n,half)));
 float iH=sat(dot(eye,half));
 float f=.022f+.978f*pow5(1-iH);
 float a2=sq(rough);
 float smooth=sq(a2/(1.f+(a2-1.f)*sq(nH)));
 float wide=min(.664f,a2*2.74f);
 float coat=sq(wide/(1.f+(wide-1.f)*sq(nH)));
 float nI=abs(dot(n,source)),nO=abs(dot(n,eye));
 float visible=ss(-.023f,.183f,dot(n,source));
 float distance=1.f/max(.139f,nI+nO);
 return f*distance*visible*(.184f*coat+.137f*wetness*coat+.733f*wetness*smooth);
}
inline V leafLight(const Surf &s,V d,float dist,int depth){
 V p=s.p-cfg.bough,n=s.n;
 float x=dot(p,R),z=dot(p,K),y=p.y;
 // Leaf-local pigments and folds.
 float footprint=dist/max(.00001f,cam.focal*s.b);
 float detail=ss(.148f,.039f,footprint);
 float phase=s.a*831.42f;
 float u=abs(s.u),v=s.v;
 float rib=ss(.059f+footprint,.001f,u)*ss(.981f,.33f,v)*detail;
 float fine=nn(139.f*s.a+1.41f*u,phase+v*5.21f);
 float run=nn(phase+2.461f*s.u,4.97f*v-1.11f*u);
 // Unresolved changes in cuticle thickness are stationary on each blade.
 float age=ss(.12f,.83f,nn(77.36f*s.a,814.f*s.a));
 float wetness=ss(.241f,.841f,.54f*run+.271f*fine+.361f*age-.117f);
 float channel=ss(.11f,.63f,u)*ss(.949f,.72f,u)*ss(.223f,.746f,v);
 V diffuse=s.color*(.731f+.22f*fine+.241f*v+.137f*channel);
 diffuse*=mix(V(.889f,1.078f,.636f),V(.641f,.868f,.724f),age);
 diffuse=mix(diffuse,diffuse*V(1.7f,1.213f,.924f)+V(.034f,.036f,.007f),rib);
 // Wind moves leaves through light: the branches above, the water
 // below and the separate aperture over the bank each have their
 // own ray visibility. Apertures live in metres in the garden.
 float ao=sat(s.ao),west=sat(s.window.y),up=s.surround.x;
 float below=s.surround.y,east=s.surround.z;
 float facing=abs(n.y),key=abs(dot(n,cfg.sun));
 float dome=abs(dot(n,highSky)),pond=abs(dot(n,reflectedSky)),side=abs(dot(n,bankSky));
 float clump=fb3(p*3.78f+Y*1.567f);
 float shade=ss(.197f,.779f,volume(p*8.17f)+(clump-.53f)*.324f);
 float stripe=x-.82f*y+.22f*z+.317f*(clump-.45f);
 float high=ss(.333f,.746f,y-.214f*z);
 float outer=ss(-.104f,-.759f,x+.42f*z+.184f*(clump-.56f))*high;
 float back=ss(.931f,1.527f,x)*ss(.53f,.038f,z)*ss(.613f,.794f,y);
 float middle=ss(-.871f,-.363f,x)*ss(.889f,.31f,x);
 float old=ss(.784f,.46f,y-.124f*z)*ss(.107f,.488f,z);
 float arch=expf(-sq((stripe+.413f)/.192f))*high*middle;
 float lifting=ss(.16f,.77f,y-.461f*z);
 float film=ss(.279f,.789f,.469f*wetness+.459f*fine+.172f*channel+.219f*shade-.096f);
 // The large sky contributes green return from the forest and a
 // cooler, smaller patch above the open water. Older, low leaves
 // receive less light through the palisade of shaded shoots.
 V room=V(.616f,.987f,.524f)*(.111f+.397f*ao)*(.701f+.314f*facing);
 V bottom=V(.341f,.887f,.717f)*(.289f*below)*(.418f+.582f*pond);
 V zenith=V(.507f,1.173f,.871f)*(.917f*up)*(.31f+.69f*dome)*(.611f+.58f*high);
 V ambient=diffuse*(room+bottom+zenith)*(.789f+.344f*shade);
 // The curled edge of the hanging shoot is backlit by the pond.
 // The stem between it and the main branch screens the diffuse
 // dome. Leave the specular image of the sky intact.
 float hush=.928f;
 const float field=.71f;
 float hanging=ss(.17f,-.462f,x)*ss(.844f,.461f,y-.061f*z);
 float keel=ss(.91f,.749f,y)*ss(.482f,.089f,y)*ss(.316f,-.021f,x);
 float fork=ss(.14f,-.618f,x)*ss(.669f,.314f,y)*ss(.022f,.386f,z);
 float recess=sat(.621f*hanging+.492f*keel+.261f*fork);
 float cavity=ss(.188f,.811f,.64f*shade+.135f*film+.311f*clump+.061f*up);
 float highlight=ss(.289f,.872f,.46f*ao+.58f*up+.32f*wetness-.113f*west);
 float membrane=(.706f+.38f*v-.37f*rib)*(.423f+.577f*key);
 float direct=west*(.693f+.416f*outer)+.143f*sat(s.sun);
 V transmitted=mix(V(.761f,1.117f,.46f),V(1.377f,1.214f,.614f),outer);
 V keyLight=diffuse*transmitted*direct*membrane*(.646f+.826f*cfg.sunshine);
 V rim=diffuse*V(.717f,1.053f,.636f)*(.27f+.78f*side)*east;
 V sky=V(.009f,.329f,.527f)*(.164f+.866f*up)*arch*(.116f+.711f*film+.533f*dome)*(.531f+.746f*shade);
 float rough=.168f+.177f*(1.f-wetness);
 float above=wetLayer(n,-d,highSky,rough,film);
 float water=wetLayer(n,-d,reflectedSky,rough,film);
 float low=wetLayer(n,-d,bankSky,rough,film);
 float sun=wetLayer(n,-d,cfg.sun,.184f,film);
 V glint=V(2.614f,5.153f,6.81f)*(up*above)+V(9.461f,10.11f,7.83f)*west*sun;
 glint+=V(1.37f,3.32f,2.72f)*water*below+V(2.12f,5.21f,4.41f)*low*east;
 V westward=V(.109f,.236f,.054f)*outer*(.324f+.589f*up+.24f*west)*(.34f+.26f*shade+.67f*film);
 V opposite=V(.097f,.267f,.114f)*back*(.244f+.742f*east+.34f*below)*(.616f+.681f*film);
 V scene=(ambient+keyLight+rim)*(.953f-.229f*old);
 // Fresnel return from the far pond. A broad lobe reaches
 // between shoots. A narrower lobe catches edges of the wet film.
 float pondSide=ss(.812f,.406f,y-.113f*z)*ss(.872f,.019f,x)*ss(-.284f,.114f,z);
 float trough=ss(.829f,.371f,y+.113f*x)*ss(-.039f,.551f,z)*ss(.482f,.017f,x);
 float arm=ss(.383f,.881f,y-.047f*z)*ss(.771f,.287f,x)*ss(-.579f,-.167f,x);
 float spray=ss(.051f,-.684f,x)*ss(.912f,.521f,y-.18f*z);
 V refl=reflect(d,n);
 float gap=ss(.197f,.866f, .89f*below+.487f*up+.16f*east);
 float cloud=ss(.279f,.746f,.337f*film+.368f*shade+.569f*age);
 float cover=ss(.329f,.735f, .341f*clump+.471f*ao+.291f*film+.28f*up-.129f*west);
 float reflected=ss(.338f,.941f,dot(refl,reflectedSky));
 float trim=ss(.182f,.858f, v+.123f*fine-.344f*u);
 float glisten=ss(.39f,.791f,.677f*wetness+.398f*reflected+.141f*cloud+.114f*east);
 float moisture=ss(.58f,.883f,.751f*film+.243f*run+.211f*channel);
 V sideSky=V(.047f,.149f,.019f)*lifting*(.847f*outer+.387f*arm)*(.313f+.739f*cover)*(.241f+.853f*dome);
 sideSky+=V(.031f,.147f,.083f)*back*(.197f+.731f*cloud)*(.188f+.814f*pond);
 sideSky+=V(.031f,.263f,.061f)*arm*ss(.231f,.617f,up+.114f*west)*(.317f+.719f*cloud)*(.439f+.61f*cover);
 V returned=V(.018f,.082f,.049f)*pondSide*(.074f+.926f*gap)*(.264f+.787f*pond);
 returned+=V(.016f,.093f,.046f)*trough*cover*below*(.162f+.74f*film);
 V silver=V(.127f,.436f,.482f)*gap*sq(glisten)*(.171f+.714f*reflected+.731f*moisture)*(.167f+.782f*trim);
 silver+=V(.118f,.346f,.491f)*up*sq(moisture)*(.143f+.73f*ss(.326f,.879f,dot(refl,highSky)));
 V edgeLight=silver*(.381f*spray+.31f*trough+.461f*pondSide+.441f*back);
 float amber=pow8(sat(dot(refl,cfg.sun)));
 V glaze=V(.387f,.617f,.493f)*sq(moisture)*west*(.217f+1.613f*amber+.132f*cover);
 glaze+=V(.016f,.173f,.319f)*ss(.156f,.89f,dot(refl,highSky))*film*arch*up;
 float intensity=1.119f+.193f*lifting*middle+.147f*spray;
 float fill=.413f;
 float sheen=.639f;
 const float amount=.779f;
 scene+=sideSky*(.571f+.347f*back);
 scene+=(returned+edgeLight)*fill;
 scene+=glaze*.361f*sheen;
 scene*=1.f+.129f*back-.109f*ss(.416f,.731f,x)*ss(1.313f,.84f,x);

 // At a lobe margin the thin tissue passes more diffuse light
 // and is rarely flat enough for a coherent wet reflection.
 float edge=ss(.577f,.991f,u)*ss(.059f,.491f,v);
 float span=ss(.527f,.811f,y-.172f*z)*ss(.811f,.36f,x)*ss(-.849f,-.224f,x);
 V softness=diffuse*(.117f+.367f*west+.193f*up+.172f*below)*edge;
 scene*=1.f-.187f*edge;
 glint*=sheen*(1.f-.37f*edge);
 glint+=V(.119f,.551f,.619f)*sq(moisture)*up*(.184f+.864f*dot(n,d)*dot(n,d))*(.31f+.691f*span+.317f*back)*sheen;
 sky*=mix(V(1),V(.734f,.941f,.71f),ss(.33f,.748f,cover));
 // A humid film should have a direction. Suppress the nearly
 // constant component away from the reflection, preserve the local
 // cold highlights along the folded tip.
 float grazing=ss(.773f,.138f,abs(dot(n,d)));
 float tilt=sat(dot(refl,highSky));
 float bright=sat(.93f*outer+.37f*west);
 float tension=ss(.237f,.882f,.58f*channel+.43f*run+.33f*film);
 float horizon=ss(.33f,.901f,reflected+.13f*grazing);
 float reflection=.176f+.657f*tilt+.511f*horizon+.23f*grazing;
 glint*=1.f+(.677f*reflection-.59f)*amount;
 float clear=ss(.54f,.039f,grazing)*ss(.111f,.691f,tilt);
 scene+=V(.146f,.357f,.49f)*amount*sq(tension)*sq(moisture)*(up*clear+below*.42f*horizon)*(.46f+.621f*trim);
 glint+=V(.273f,.433f,.369f)*amount*west*sq(tension)*(.137f*trim+.293f*grazing+.536f*amber)*(.623f+.417f*outer);
 // Smaller openings among the boughs shape the secondary colours.
 float split=ss(.317f,.709f,.66f*shade+.178f*film+.227f*clump+.141f*cover);
 float breakLight=(.413f-.792f*split)*(.61f+.39f*middle);
 intensity*=1.f-.361f*amount*breakLight;
 scene*=mix(V(1),V(1.09f,.96f,.71f),amount*.723f*middle*lifting);
 sky*=mix(V(1),V(.791f,.811f,1.312f),amount*.77f);
 sky*=1.f+amount*(.921f*split-.537f);
 V milky=V(.244f,.514f,.591f)*west*sq(film)*(.23f+.47f*tilt+.39f*grazing)*outer;
 scene+=amount*milky*(1.f-.477f*hush);
 scene*=1.f+amount*.13f*back;
 scene+=amount*V(.004f,.079f,.047f)*spray*ss(.212f,.723f,below+.517f*up-.312f*shade)*(.297f+.543f*film+.427f*pond);
 scene*=1.f-.17f*amount*edge*bright;
 float wall=ss(.261f,.863f,outer+.148f*film-.091f*shade);
 float canopy=ss(-.178f,.421f,x)*ss(1.167f,.517f,x)*ss(.39f,.69f,y);
 float top=ss(.463f,.783f,y+.24f*z)*ss(.229f,-.449f,x);
 float blocks=ss(.891f,.281f, .46f*cavity+.136f*run+.58f*highlight);
 float stream=ss(.332f,.871f,.341f*clump+.329f*cover+.312f*age+.421f*film-.173f*shade);
 float obstructed=sat(.631f*recess+.244f*spray+.233f*old*spray);
 float rear=ss(.9f,.16f,y-.42f*z)*ss(.14f,.53f,z)*ss(1.12f,.653f,x);
 V tissue=scene*intensity+westward+opposite+softness;
 tissue*=1.f-hush*(.058f+.177f*top+.143f*canopy+.081f*wall)*(.517f+.509f*blocks);
 tissue*=1.f-hush*obstructed*(.433f+.243f*blocks);
 tissue*=mix(V(1),V(.976f,1.0f,.806f),hush*ss(.263f,.84f,lifting+.31f*arm)*middle);
 sky*=V(.84f,.932f,.757f)*(1.f+.257f*hush*stream);
 glint*=1.f-.273f*hush*(top*.81f+obstructed*.947f);
 V fineSky=V(.047f,.232f,.276f)*sq(stream)*(.307f+.817f*moisture)*(.344f+.667f*reflected)*gap;
 V slit=V(.127f,.431f,.51f)*ss(.317f,.931f,cover+.19f*trim)*sq(cavity)*sq(moisture)*(.21f+.681f*reflected+.329f*tilt);
 tissue+=hush*(fineSky+slit)*(.617f*obstructed+.431f*rear+.66f*back);
 // Pale mint on young leaves, malachite in the heart. Let
 // the reflected sky turn blue only at favourable grazing angles.
 float crownLight=ss(.08f,-.481f,x)*ss(.416f,.689f,y+.183f*z)*ss(.756f,.121f,z);
 float under=ss(.231f,.746f,y-.611f*z)*ss(.799f,.399f,y+.031f*z);
 float front=ss(-.723f,-.207f,x)*ss(.787f,.23f,x)*ss(.11f,.661f,z);
 float skyLine=sat(.171f+.6f*horizon+.841f*tilt+.229f*grazing+.213f*clear);
 float clearCut=ss(.296f,.777f,.49f*cloud+.412f*reflection+.21f*cover+.214f*split-.12f*east);
 sky*=1.f-field*(.726f-.738f*clearCut)*(.661f+.324f*front);
 sky*=mix(V(1),V(.436f,.786f,.964f),field);
 tissue*=mix(V(1),V(.897f,1.041f,.617f),field*ss(.091f,.741f,.31f*front+.561f*hanging+.61f*lifting));
 glint*=1.f-field*(.513f-.517f*skyLine);
 tissue*=1.f+field*(.157f*crownLight*(.51f+.677f*cavity)+.129f*front*under);
 tissue+=V(.019f,.162f,.006f)*field*arm*ss(.22f,.813f,cover)*(.279f+.437f*dome+.16f*side);
 glint+=V(.139f,.39f,.472f)*field*back*sq(tension)*(.17f+.57f*east+.33f*tilt)*(.224f+.71f*skyLine);
 // A cooler patch behind the underside of the leader. The
 // foreground shield only darkens the shoots on this side of it.
 float canopySide=ss(-.023f,.307f,z);
 float hangingShadow=ss(.627f,.859f,x)*ss(.618f,.941f,y)*ss(.162f,.31f,z);
 float ridge=sat(.799f*ss(.446f,.818f,x-.113f*(y-.867f))*ss(.583f,.849f,y)*canopySide+.237f*hangingShadow);
 float recessLight=ss(.153f,-.393f,z)*ss(.793f,1.281f,x)*ss(.632f,.97f,y);
 float step=ss(.576f,.977f,y-.13f*z);
 float deep=ss(.216f,.472f,z)*ss(.651f,1.036f,y)*ss(.673f,.149f,x);
 float upper=ss(.623f,1.144f,y)*ss(-.696f,-.181f,x);
 // The shadow belongs to the curved leader, not the whole side
 // of the tree. Measure distance from the tangent plane of the
 // fork. Its outer leaves see another opening over the lake.
 float bendLine=x-1.043f*y+.272f-.176f*(z-.413f)+.179f*sq(y-1.131f);
 float core=ss(-.136f,.052f,bendLine)*ss(.334f,.133f,bendLine);
 float rimLight=ss(.115f,.232f,bendLine)*ss(.476f,.321f,bendLine);
 float skyEdge=ss(.236f,-.274f,bendLine)*ss(-.584f,-.247f,bendLine);
 float gapLight=.954f;
 constexpr float distanceLight=.558f;
 float boughShade=ridge;
 ridge*=mix(1.f,(.046f+.954f*core),gapLight);
 V shaded=tissue+sky;
 shaded*=1.f-.648f*ridge-.139f*step-.173f*deep;
 glint*=1.f-.817f*ridge-.128f*upper;
 shaded*=mix(V(1),V(.747f,.937f,1.297f),upper*.81f);
 shaded+=recessLight*V(.149f,.354f,.188f)*(.317f+.933f*shade)*(.417f+.49f*cover+.563f*tilt);
 float greenSpot=ss(-.426f,.006f,x)*ss(.67f,.31f,x)*ss(.741f,1.008f,y-.087f*z);
 shaded*=1.f-.231f*greenSpot*(.282f+.71f*canopySide);
 shaded+=V(.02f,.191f,.127f)*ss(.913f,.416f,y+.617f*z)*recessLight*(.151f+.763f*cavity);
 float portal=boughShade*gapLight*skyEdge;
 float fringe=gapLight*rimLight*canopySide*ss(.61f,.955f,y);
 float growing=ss(.17f,.69f,.49f*cover+.361f*split+.413f*wetness-.214f*cavity);
 V turquoise=V(.028f,.221f,.147f)*(.412f+.676f*wetness)*(.329f+.779f*pond);
 turquoise+=V(.024f,.219f,.286f)*(.211f+.693f*clearCut)*(.216f+.733f*moisture);
 shaded+=turquoise*portal*(.381f+.695f*growing);
 shaded+=V(.024f,.123f,.047f)*fringe*(.183f+.84f*split)*(.214f+.726f*facing);
 shaded+=V(.008f,.061f,.037f)*ss(.717f,1.212f,y)*middle*amount*(.227f+.771f*shade)*ss(.116f,.641f,x);
 // Penumbra from the outermost spray. The back of the next
 // crown is lit by a larger sky opening just beyond the bough.
 float rearWindow=ss(.843f,1.123f,x)*ss(.068f,-.36f,z)*ss(.747f,.964f,y);
 float rainEdge=ss(.421f,.842f,.389f*clump+.457f*film+.312f*shade+.261f*ao-.128f*cover);
 float lightBank=ss(.888f,1.223f,x)*ss(.69f,.281f,z)*ss(.676f,.873f,y);
 float sideFace=ss(.034f,.437f,x)*ss(.936f,.686f,x)*ss(.626f,.976f,y-.091f*z);
 float openEast=ss(.118f,.236f,bendLine)*ss(.509f,.258f,bendLine)*ss(.44f,.139f,z);
 shaded*=1.f+distanceLight*(.241f*portal+.142f*sideFace+.771f*openEast);
 shaded+=V(.047f,.214f,.197f)*distanceLight*sideFace*(.241f+.751f*clearCut)*(.264f+.537f*rainEdge);
 shaded*=mix(V(1),V(.843f,.803f,.731f),distanceLight*rearWindow*(1.f-.8f*rainEdge));
 glint+=V(.187f,.421f,.434f)*distanceLight*lightBank*sq(film)*sq(grazing)*(.41f+.687f*split);
 shaded+=V(.123f,.473f,.211f)*distanceLight*openEast*(.266f+.591f*split+.45f*cover);
 shaded+=V(.037f,.19f,.089f)*distanceLight*rimLight*boughShade*(.26f+.871f*rainEdge);
 float lead=ss(.21f,-.438f,x)*ss(.507f,.853f,y)*ss(-.83f,-.279f,z);
 shaded*=mix(V(1),V(1.103f,.926f,.783f),lead*distanceLight*(.291f+.611f*cavity));
 return shaded+glint+V(.001f,.006f,.002f);
}
}
