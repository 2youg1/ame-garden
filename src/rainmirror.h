#pragma once
#include "acerframe.h"
#include "interface.h"
#include "pooldepth.h"
#include "mirrorcone.h"
#include "virtualimage.h"
namespace momiji {
// Deep green pond under the open bank. The normal field is traced to
// the actual overhang. Distinct light reaches the volume below and the
// distant reflecting hemisphere. The same waves bend both directions.
inline V pond(V p,V d,V n,V r,float length,float&focus,float disturbance,V image,float distance,mirrorLens::Reflection *through=nullptr){
 auto ray=dielectric::split(d,n,1.f/dielectric::green);
 float f=ray.reflectivity;
 image=cone.radiance(p,r,length,distance,disturbance,image);
 V local=p-cfg.bough;
 float x=dot(local,R),z=dot(local,K);
 float close=cone.occlusion(p,r,length,distance,ss(3.48f,1.12f,distance));
 float contrast=ss(.00191f,.041f,disturbance);
 float wetLength=0;
 V body=pondweed::submerge(p,ray.through,close,contrast,&wetLength);
 // Coordinates on the sky hemisphere. The bough, refraction and
 // the surface have their own depth, never this distant projection.
 float u=dot(r,R),y=r.y;
 float head=ss(.26f,.123f,y);
 float toe=ss(1.569f,2.031f,z+.097f*x);
 float bank=ss(-.031f,-.182f,u);
 float east=ss(.147f,.26f,u-.356f*(y-.26f));
 float arch=ss(.052f,.15f,u)*ss(.241f,.122f,u);
 float forest=fb(u*21.71f+y*3.31f,y*4.41f-.36f*u);
 float spine=.416f*forest+.584f*nn(u*39.26f+y*3.714f+forest*.712f,y*3.912f);
 float columns=ss(.316f,.718f,spine);
 float high=ss(.291f,.687f,nn(u*13.61f-.78f*y+1.72f,3.11f*y-.41f));
 float branches=fb(47.3f*u-y*4.3f,39.81f*y+forest*.51f);
 float clusters=ss(.264f,.763f,branches*.87f+spine*.216f);
 float texture=nn(132.711f*u+4.74f*branches,149.9f*y+23.14f*u);
 float tissue=ss(.34f,.767f,.68f*texture+.43f*clusters);
 // Broad illumination breaks, seen through several branches.
 float bark=ss(.419f,.638f,.64f*spine+.43f*forest);
 float crown=ss(.378f,.742f,high*.28f+.51f*bark+.33f*clusters);
 float shade=ss(.341f,.898f,volume(local*.797f));
 float bottom=ss(.254f,.383f,y)*ss(.104f,.228f,u-.47f*(y-.285f));
 V malachite(.154f,1.264f,.147f),olive(.367f,1.194f,.064f), celadon(.351f,1.199f,.423f);
 V tint=mix(malachite,celadon,ss(.297f,.162f,y)*(.797f+.19f*high));
 tint=mix(tint,olive,ss(.018f,.181f,u)*ss(.431f,.182f,y));
 float vertical=ss(.083f,.201f,y);
 float floor=.137f+.197f*bank+.077f*forest+.038f*shade;
 float skyBase=bank*head*(.271f*columns+.187f*high-.043f);
 float patterned=.204f*bank*ss(.212f,.128f,y)*(.397f*high+.721f*columns);
 float stretch=ss(.194f,.118f,y)*ss(-.145f,-.042f,u);
 float flux=(floor+skyBase+patterned)*(.812f+.373f*spine);
 flux+=.191f*bank*ss(.207f,.173f,y)+.291f*stretch+.201f*head*ss(.116f,.227f,u);
 flux+=.363f*arch*sq(bark)*ss(.207f,.377f,y)*(.31f+1.08f*clusters);
 flux*=1-.673f*toe;
 flux*=1-.557f*east*(.157f+.748f*vertical);
 // The garden reflected beyond a mesh of distinct nearer leaves.
 V env=tint*flux;
 env+=image*V(.213f,.423f,.121f)*(.19f+.61f*head+.27f*arch);
 env+=olive*(.117f*clusters+.147f*tissue)*ss(.198f,.253f,u)*head;
 env*=1-.438f*bottom;
 // Exposed water can see the ceiling through thin slits. Curves are
 // measured in angular units. Their light is sampled by the normals
 // of the same waves as the reflected leaves.
 auto cut=[&](float a,float b,float w,float h,float tilt){
  float across=u-a;
  float above=y-b-across*tilt+.00137f*(clusters-.34f);
  return expf(-sq(across/w)-sq(above/h));
 };
 float strength=.831f;
 float gaps=.471f;
 float fac=.691f;
 float clearing=.746f;
 float pinPower=.194f;

 float sapphire=ss(.118f,.238f,y)*ss(.37f,.221f,y)*ss(.036f,-.169f,u);

 float bracken=ss(-.118f,-.182f,u)*ss(.209f,.127f,y);
 float veil=ss(.86f,.21f,nn(24.f*u-3.11f*y,y*8.03f+.317f*forest)+.343f*(branches-.46f));
 float coolBack=ss(-.131f,-.196f,u)*ss(.166f,.096f,y);
 float shadowSun=ss(.128f,.21f,u)*ss(.22f,.252f,y)*ss(.37f,.282f,y);
 // Cascades of shade fall across the bank and the water under it.
 env*=1.f-strength*bracken*(.091f+.421f*veil);
 body*=1.f-strength*bracken*(.021f+.184f*veil);
 env+=V(.152f,.113f,.004f)*sq(coolBack)*(.101f+1.981f*sq(columns));
 env+=V(.019f,.022f,.236f)*sapphire*strength*(.169f+.974f*columns+.54f*forest);
 body+=V(.006f,.001f,.013f)*sapphire*strength;
 // Overlapping sky strips at several heights have distinct colour.
 float sunLeft=cut(-.231f,.204f,.026f,.00496f,.018f)+1.791f*cut(-.218f,.243f,.039f,.0073f,-.016f);
 float sunRight=.536f*cut(.212f,.212f,.024f,.0053f,-.043f)+.491f*cut(.202f,.234f,.032f,.0036f,-.015f);
 float lowerRight=cut(.168f,.244f,.016f,.00312f,.043f)+1.21f*cut(.204f,.234f,.029f,.00211f,-.057f);
 float fringe=cut(.213f,.201f,.029f,.00112f,.027f)+.228f*cut(.221f,.19f,.029f,.0021f,-.076f);
 float archGap=.681f*cut(.077f,.28f,.051f,.009f,-.092f)+.316f*cut(.121f,.27f,.049f,.007f,.033f);
 float highArc=cut(.092f,.278f,.047f,.00541f,-.104f);
 float lowerArc=cut(.061f,.288f,.039f,.0031f,.04f);
 float farGap=cut(.112f,.253f,.036f,.013f,-.028f);
 float arcTip=.751f*cut(-.113f,.291f,.026f,.00397f,-.064f);
 float glitterWest=cut(-.231f,.204f,.024f,.00148f,.014f)+2.121f*cut(-.216f,.243f,.035f,.00245f,-.031f);
 float glitterEast=cut(.204f,.213f,.024f,.00191f,.037f)+.301f*cut(.199f,.199f,.039f,.00216f,-.037f)+1.033f*cut(.193f,.23f,.032f,.00143f,-.014f);
 float folds=cut(.071f,.282f,.057f,.00186f,-.064f)+.721f*cut(.137f,.267f,.039f,.00241f,-.11f);
 float crinkle=ss(.296f,.797f,nn(3.14f*x+.092f*cfg.clock,9.16f*z-.237f*cfg.clock)+.391f*(shade-.51f));
 float piercing=ss(.39f,.701f,nn(74.922f*u+y*.114f,59.27f*y+1.41f*u)+.27f*clusters-.083f);
 float split=ss(.28f,.706f,nn(41.31f*u+3.17f*branches,37.63f*y-.83f*u)+.18f*clusters-.073f);
 float grain=ss(.316f,.776f,nn(x*31.29f-.16f*cfg.clock,z*91.371f+.92f*cfg.clock)+.317f*(tissue-.488f));
 float sieve=ss(.246f,.811f,.44f*tissue+.31f*clusters+.36f*crinkle);
 float shaft=.157f+.582f*sieve+.431f*crinkle;
 float dash=ss(.41f,.781f,.431f*grain+.38f*texture+.372f*crinkle);
 V pale(.611f,1.213f,1.047f),silver(1.417f,1.667f,1.136f);
 // The thinnest breaks in the canopy produce point highlights
 // on clusters of steep capillary facets. Narrow peaks sit on a
 // softer, lower sheet of light.
 float breeze=ss(.264f,.79f,.817f*nn(26.92f*x+.16f*cfg.clock,186.f*z+.93f*cfg.clock+.33f*spine)+.42f*grain-.154f);
 float shimmer=ss(.348f,.836f,nn(94.46f*x+.57f*cfg.clock,173.f*z-.98f*cfg.clock)*.819f+.491f*breeze+.221f*crinkle-.296f);
 float facet=.097f+.51f*breeze+2.074f*sq(shimmer);
 float westLane=cut(-.214f,.244f,.044f,.0024f,-.021f);
 float eastLane=cut(.195f,.214f,.019f,.0098f,.026f)+cut(.182f,.227f,.028f,.0074f,-.063f);
 float innerLane=cut(.067f,.281f,.063f,.0067f,.017f);
 float middleLane=cut(.112f,.282f,.036f,.00243f,.036f);
 float basePower=.817f;
 float glintPower=2.86f;
 float glare=(.239f+1.024f*sq(dash))*(.41f+.881f*tissue)*(.631f+.731f*facet);
 V openings=pale*(sunLeft*.711f+sunRight*.631f+archGap*.892f+farGap*.251f+arcTip*.821f)*shaft*basePower;
 openings+=V(.247f,1.044f,.918f)*(archGap+.312f*farGap)*(.248f+.648f*split);
 openings+=silver*glintPower*glare*(.378f*glitterWest+.391f*glitterEast+.411f*folds+.74f*arcTip);
 openings+=V(.633f,2.17f,1.804f)*(.133f+.94f*tissue)*sq(dash)*(.218f*sunLeft+.341f*archGap+.471f*sunRight);
 openings+=V(.461f,1.21f,1.163f)*(highArc+lowerArc+lowerRight+fringe)*basePower*(.181f+.634f*piercing+1.053f*split);
 openings+=V(.931f,1.371f,1.624f)*(.269f+.917f*split)*(.372f+1.262f*piercing)*fringe;
 openings+=V(1.313f,2.137f,1.621f)*(.17f+.944f*split)*(.281f+.947f*grain)*(lowerRight+.383f*arcTip);
 openings*=.742f+.279f*split+.179f*tissue;
 openings+=V(1.96f,2.48f,2.06f)*(.14f+1.739f*strength)*sq(shimmer)*(.117f+.861f*split)*(.314f*westLane+.363f*eastLane+.613f*innerLane+.537f*middleLane);
 openings+=V(.398f,.947f,1.531f)*(.476f+.612f*shimmer)*westLane*(.34f+.836f*crinkle);
 openings+=V(.331f,1.218f,1.468f)*middleLane*(.181f+.538f*crinkle+.461f*grain);
 // Haze across a group of finer reflected twigs, separated
 // from the near moving points of reflected light.
 float fogBank=ss(.163f,.216f,u)*ss(.237f,.201f,y);
 float glaze=ss(.14f,.921f,.73f*veil+.441f*split+.092f*grain);
 openings*=1.f-.619f*fogBank*(1.f-.766f*glaze)-.13f*farGap;
 env+=V(.138f,.263f,.146f)*fogBank*(.129f+.46f*glaze);
 // Broad reflections arrive through groups of near-parallel openings.
 // The fine glitter samples narrow gaps in the same reflecting hemisphere.
 float bankRim=ss(.136f,.213f,u)*ss(.276f,.231f,y);
 float acrossArm=ss(.182f,.105f,u)*ss(.213f,.263f,y)*ss(.332f,.291f,y)*ss(-.088f,.041f,u);
 float clearPond=ss(.29f,.189f,y)*ss(-.139f,-.216f,u);

 openings*=1.f-fac*(.744f*bankRim+.416f*acrossArm+.29f*clearPond);
 float fineAngle=ss(.38f,.753f,nn(31.764f*u+.101f*spine,361.f*y-6.489f*u+.473f*clusters)
                              +.143f*grain+.198f*texture-.12f);
 float jagged=ss(.33f,.827f,nn(133.156f*u+1.314f*branches,733.947f*y+4.17f*u)+.69f*breeze+.17f*grain-.513f);
 float flicker=ss(.33f,.841f,nn(x*39.371f-tissue*.37f-cfg.clock*.33f,z*115.341f+grain*.516f+cfg.clock*1.03f)+.29f*breeze-.14f);
 float beams=ss(.184f,.769f,.782f*crinkle+.341f*clusters+.247f*grain-.134f);
 float focal=max(.000087f,1.f/cam.focal);
 auto aperture=[&](float cx,float cy,float w,float h,float tilt){
  float dx=(u-cx)/w,dy=(y-cy-tilt*(u-cx));
  float inv=1/sqrtf(sq(h)+sq(focal)*.163f);
  return expf(-sq(dx)-sq(dy*inv))*h*inv;
 };
 float loft=aperture(.219f,.203f,.023f,.00064f,.052f)+aperture(.193f,.216f,.041f,.00085f,-.043f)
           +aperture(.201f,.221f,.016f,.00085f,-.041f)+aperture(.221f,.214f,.021f,.00056f,.003f);
 float tail=aperture(.208f,.233f,.034f,.00128f,-.008f)+aperture(.189f,.212f,.028f,.00161f,.045f)
           +aperture(.208f,.198f,.026f,.0017f,-.074f);
 float top=aperture(.223f,.189f,.037f,.0021f,-.073f);
 float bankGlow=aperture(.207f,.221f,.031f,.016f,-.019f)+.31f*aperture(.201f,.2f,.036f,.007f,.013f);
 float silverBend=aperture(.052f,.283f,.054f,.0039f,-.016f)+.714f*aperture(.092f,.276f,.057f,.00411f,-.063f);
 float west=aperture(-.235f,.204f,.026f,.00316f,.013f)+.816f*aperture(-.214f,.242f,.038f,.00417f,-.016f);
 float pinholes=ss(.571f,.83f,.381f*fineAngle+.27f*jagged+.51f*flicker+.27f*shimmer-.163f);
 float filament=ss(.387f,.729f,.647f*jagged+.377f*texture+.313f*breeze-.191f);
 float needles=ss(.619f,.907f,.431f*filament+.513f*pinholes+.47f*shimmer-.081f);
 V reflectedSun=V(2.346f,2.917f,1.74f)*(loft+.481f*tail+.567f*top)*(.07f+.737f*filament)*(.146f+.814f*beams);
 reflectedSun+=V(3.517f,4.741f,3.39f)*sq(pinholes)*(.19f+.96f*fineAngle)*(1.321f*bankGlow+.629f*silverBend+.573f*west);
 reflectedSun+=V(9.413f,10.862f,9.498f)*needles*(.741f+jagged)*(.817f*bankGlow+1.07f*silverBend+.51f*west);
 V broadGap=V(.421f,1.387f,1.381f)*(.641f+.539f*split)*(
     aperture(.147f,.27f,.042f,.00261f,.009f)
    +aperture(.105f,.275f,.034f,.00394f,-.014f)
    +.416f*aperture(.178f,.248f,.016f,.00326f,.011f));
 broadGap+=V(.217f,1.642f,1.491f)*(.156f+.804f*piercing)*(
     aperture(.172f,.224f,.022f,.00166f,.018f)
    +aperture(.208f,.202f,.019f,.00191f,.082f)
    +aperture(.223f,.234f,.018f,.00116f,.014f)
    +.911f*aperture(.169f,.245f,.018f,.00171f,.009f));
 // The overhanging bough breaks the opposite bank reflection
 // into separate glints, clear so the water between them reads.
 float lightWell=ss(.403f,.736f,.334f*high+.347f*spine+.413f*clusters+.161f*grain);
 float eastBreak=ss(.117f,.187f,u)*ss(.283f,.232f,y);
 float glazeBreak=ss(.339f,.677f,.371f*bark+.217f*shade+.542f*veil+.093f*fineAngle);
 float skyShade=ss(.316f,.728f,.412f*forest+.341f*texture+.418f*clusters-.116f*split);
 float cloudGap=ss(.264f,.713f,.369f*tissue+.519f*clusters+.214f*shimmer);
 float salt=ss(.287f,.746f,.376f*grain+.502f*split+.319f*fineAngle);
 V gapsLight=.814f*broadGap+openings;
 gapsLight*=1.f-clearing*(.671f*eastBreak*(1-.86f*lightWell)+.381f*acrossArm*(1.f-.681f*salt));
 env+=pinPower*reflectedSun+gapsLight;
 float skyFar=ss(.123f,.186f,u)*ss(.283f,.211f,y)*ss(.156f,.211f,y);
 env*=1.f-.331f*clearing*skyFar*(1.f-.821f*glazeBreak);
 env+=clearing*V(.67f,1.313f,.999f)*skyFar*sq(cloudGap)*sq(salt)*(.16f+.994f*shimmer);
 float channels=.586f*aperture(.171f,.231f,.032f,.0016f,-.02f)
     +aperture(.203f,.218f,.041f,.00163f,.021f)
     +.79f*aperture(.162f,.211f,.033f,.00122f,.027f);
 env+=clearing*V(1.631f,2.232f,1.733f)*channels*sq(skyShade)*(.131f+1.641f*sq(beams));
 env*=1.f-.157f*bankRim*(.394f+.581f*crinkle);
 body*=1.f-.117f*bankRim;
 float outer=ss(-.081f,-.187f,u)*ss(.213f,.297f,y)*ss(.416f,.369f,y);
 env+=V(.031f,.298f,.082f)*outer*(.231f+.821f*glaze)*(.366f+.649f*clusters);
 body*=1.f-.219f*outer*ss(.187f,.754f,spine)*(.233f+.683f*branches);
 env+=V(.103f,.198f,.099f)*head*ss(.031f,-.141f,u)*(.221f+.771f*columns);
 env+=V(.051f,.101f,.016f)*bank*ss(.325f,.229f,y)*ss(.123f,.21f,y)*(.14f+.691f*high+.55f*split);
 float bedEdge=ss(-.021f,-.171f,u)*ss(1.832f,1.63f,z)*ss(-1.8f,.42f,z);
 float back=ss(.28f,.214f,y)*ss(.186f,.241f,u);
 env+=V(.29f,.571f,.039f)*back*(.06f+.347f*clusters);
 float leftSpine=ss(.135f,.043f,abs(y-.327f))*ss(-.071f,-.166f,u);
 env+=V(.016f,.332f,.038f)*leftSpine*(.664f*clusters+.317f*crinkle+.41f*sq(split));
 env*=1-.413f*ss(.017f,-.104f,u)*ss(-.197f,-.116f,u)*ss(.274f,.341f,y);
 env+=V(.131f,.578f,.412f)*cut(.011f,.282f,.086f,.0036f,.031f)*(.24f+.733f*tissue)*grain;

 // Reflected foliage in the immediate foreground blocks the distant
 // light. The virtual image is evaluated at its own ray intersection.
 V sample=local+r*min(2.48f,distance);
 float stand=fb3(sample*3.04f);
 float patch=ss(.35f,.78f,stand+.191f*(columns-.36f));
 float side=ss(.383f,.251f,y);
 float shoot=ss(.073f,.281f,image.y);
 float shape=ss(.37f,.767f,.493f*patch+.59f*shoot+.217f*clusters);
 V near=image*V(.361f,1.083f,.376f)*(.466f+.918f*shape+.261f*side);
 near+=V(.002f,.092f,.019f)*(.171f+.744f*forest+.289f*shade);
 near+=V(.006f,.326f,.056f)*shape*sq(patch)*(.171f+.927f*side);
 near+=V(.079f,.659f,.487f)*cut(-.047f,.309f,.077f,.024f,-.019f)*(.082f+1.683f*sq(shape));
 near*=1-.457f*toe;
 float occ=ss(.073f,.861f,close);
 env=mix(env,near,occ*.924f);
 // The canopy of the eastern bank also shades the bottom.
 float lee=ss(.031f,.241f,u-.17f*(y-.228f))*ss(.148f,.259f,y);
 float deep=ss(.109f,.228f,u-.33f*(y-.323f))*ss(.171f,.277f,y);
 float shadows=ss(.27f,.826f,.26f*spine+.561f*shade+.36f*forest);
 env*=1-.489f*deep*(.38f+.629f*shadows);
 body*=mix(V(1),V(.843f,1.041f,.757f),ss(.216f,.317f,y));
 body*=1-.199f*lee-.412f*deep*(.476f+.57f*shadows)-.139f*bottom;
 body*=1-.187f*occ*side;
 body*=1-.187f*toe;
 float deepLeft=ss(-.013f,-.145f,u)*ss(.243f,.336f,y);
 body+=V(.001f,.017f,.003f)*bedEdge*(.337f+.641f*columns);
 body*=1-.227f*ss(-.041f,-.098f,u)*ss(-.182f,-.111f,u)*ss(.268f,.298f,y)*ss(.377f,.316f,y);
 body*=mix(V(1),V(.779f,.968f,.792f),deepLeft);
 env*=mix(V(1),V(.784f,.982f,.843f),ss(.212f,.319f,y));
 env+=V(.074f,.586f,.042f)*ss(.112f,.163f,u)*ss(.257f,.183f,u)*ss(.201f,.306f,y)*ss(.396f,.317f,y)*(.186f+.734f*sq(tissue))*bark;
 float swaying=nn(52.114f*u+6.671f*y+branches*.445f,29.173f*y-7.829f*u);
 float rank=.369f*branches+.383f*swaying+.249f*clusters;
 float trees=ss(.391f,.731f,nn(46.17f*u+5.318f*y+2.43f*rank,6.911f*y+.223f*clusters));
 float outcrop=ss(.089f,.162f,u)*ss(.251f,.188f,u)*ss(.216f,.308f,y)*ss(.411f,.32f,y);
 env+=V(.047f,.323f,.026f)*(.281f+1.63f*trees)*outcrop*(.419f+.73f*split+.53f*tissue);
 env+=V(.015f,.374f,.084f)*ss(.146f,.238f,u)*ss(.239f,.327f,y)*ss(.39f,.327f,y)*sq(piercing)*(.241f+.86f*crinkle)*(.417f+1.331f*trees);

 env+=V(.024f,.324f,.041f)*ss(.281f,.31f,y)*ss(.366f,.317f,y)*arch*sq(crown)*(.38f+.71f*crinkle);
 // Trees in the sheltered corner. Umbra is broken by narrow
 // openings and by the reflected hue of a low, cool branch.
 float overhang=ss(.249f,.309f,y)*ss(.048f,.128f,u)*ss(.223f,.164f,u);
 float arbor=ss(.34f,.733f,.33f*columns+.283f*clusters+.258f*piercing+.269f*trees);
 float shadowGap=ss(.295f,.374f,y)*ss(.395f,.311f,y)*ss(.114f,.223f,u)*ss(.246f,.184f,u);
 float wash=ss(.277f,.324f,y)*ss(.096f,.012f,u)*ss(-.113f,-.037f,u);
 env*=1.f-strength*(.61f*overhang*(.312f+.793f*(1-arbor))+.373f*wash+.275f*shadowSun*(1.f-.914f*clusters));
 body*=1.f-strength*(.352f*overhang*(.194f+.689f*(1-arbor))+.304f*wash*ss(.396f,.332f,y)+.219f*shadowSun*(1.f-.896f*arbor));
 env+=V(.061f,.741f,.316f)*shadowGap*sq(shimmer)*sq(piercing)*(.14f+1.651f*trees);
 env+=V(.044f,.441f,.316f)*cut(.227f,.261f,.028f,.011f,.043f)*sq(split)*(.126f+.98f*grain);
 env+=V(.023f,.611f,.33f)*wash*ss(.318f,.289f,y)*sq(patch)*(.341f+.614f*grain);
 float surround=ss(.243f,.314f,y)*ss(.183f,.085f,u)*ss(-.13f,-.067f,u);
 env*=mix(V(1),V(.613f,1.049f,.492f),surround*.834f);
 body*=mix(V(1),V(.647f,1.178f,.447f),surround*ss(-.01f,.416f,z));
 float violet=ss(.334f,.262f,y)*ss(.191f,.271f,y)*ss(.119f,.203f,u);
 env*=mix(V(1),V(.871f,1.046f,.521f),violet*strength*(.963f-.682f*ss(.13f,.811f,openings.y)));
 // Mix coherent patches into the far row of trees. These are
 // directions above the bank, perturbed by the same surface slopes.
 float treeLine=ss(.043f,.134f,u)*ss(.298f,.251f,u)*ss(.232f,.276f,y)*ss(.388f,.338f,y);
 float plume=ss(.29f,.756f,.341f*tissue+.341f*branches+.341f*trees+.196f*grain-.143f*rank);
 float spots=ss(.27f,.79f,nn(102.432f*u-8.491f*y+1.631f*rank,93.64f*y+.417f*spine)+.186f*(tissue-.532f));
 float scatter=ss(.384f,.693f,.29f*grain+.34f*split+.392f*spots+.36f*rank-.22f);
 float mass=ss(.247f,.836f,.489f*plume+.364f*rank+.29f*clusters+.191f*spine-.191f);
 float jet=ss(.496f,.811f,.49f*plume+.49f*spots+.533f*scatter-.11f-.17f*split);
 float slot=ss(.161f,.201f,u-.34f*(y-.324f))*ss(.257f,.197f,u-.17f*(y-.312f));
 float ribbons=cut(.181f,.258f,.025f,.0028f,.061f)+.417f*cut(.239f,.273f,.039f,.0044f,-.134f);
 float sashes=cut(.168f,.274f,.047f,.002f,.031f)+cut(.184f,.306f,.038f,.00164f,-.113f)+.517f*cut(.247f,.296f,.043f,.0029f,-.119f);
 float shadowLine=treeLine*ss(.291f,.341f,y)*ss(.231f,.17f,u);
 float canopy=treeLine*ss(.139f,.199f,u);
 env*=1.f-.357f*treeLine*(1.f-mass)*gaps;
 body*=1.f-.219f*treeLine*(1.f-mass)*gaps;
 env+=V(.076f,.571f,.027f)*gaps*treeLine*slot*(.31f*sq(mass)+1.397f*sq(plume))*(.307f+.768f*scatter+.314f*crinkle);
 env+=V(.063f,.692f,.423f)*gaps*ribbons*(.416f+.631f*split)*(.33f+.819f*tissue);
 env+=V(.237f,1.246f,.739f)*gaps*sashes*(.224f+.836f*grain)*(.194f+.747f*trees+.642f*plume);
 env+=V(.246f,1.051f,.481f)*gaps*treeLine*jet*sq(shimmer)*(.12f+.782f*slot+.36f*canopy);
 env+=V(.028f,.53f,.03f)*gaps*shadowLine*sq(plume)*sq(spots);
 // A low dark clump interrupts the outer line of the bank.
 float returnShade=ss(.071f,.183f,u-.39f*(y-.281f))*ss(.182f,.269f,y);
 float closeBush=ss(.212f,.267f,u)*ss(.197f,.293f,y-.029f*branches);
 float branchWindow=ss(.039f,.104f,u)*ss(.213f,.166f,u)*ss(.237f,.286f,y)*ss(.35f,.284f,y);
 float textureBreak=ss(.23f,.691f,nn(61.711f*u+3.84f*y-1.37f*branches,52.81f*y+2.37f*u)+.33f*clusters-.18f);
 V sap=V(.119f,.417f,.024f)*branchWindow*(.179f+.614f*textureBreak+.387f*swaying);
 env+=sap*fac;
 env*=mix(V(1),V(.976f,.991f,.641f),returnShade*fac);
 body*=mix(V(1),V(.941f,.914f,.561f),returnShade*fac);
 env*=1.f-.456f*fac*closeBush*(.476f+.471f*textureBreak);
 body*=1.f-.364f*fac*closeBush;
 env+=V(.063f,.526f,.037f)*slot*ss(.26f,.319f,y)*ss(.417f,.307f,y)*(.113f+.973f*sq(tissue))*(.17f+.716f*plume);
 env+=V(.417f,.78f,.614f)*(.263f+.974f*split)*(
   aperture(.221f,.207f,.033f,.0013f,-.014f)+aperture(.202f,.184f,.041f,.0012f,.037f));
 env+=V(.19f,.876f,.691f)*(.281f+1.787f*split)*(
   aperture(.17f,.227f,.018f,.00223f,-.014f)+aperture(.208f,.199f,.015f,.00283f,.017f)
  +aperture(.182f,.257f,.026f,.00314f,.007f)+aperture(.249f,.249f,.026f,.00239f,.031f));
 env*=mix(V(1),V(.764f,.792f,.731f),ss(.21f,.327f,y)*east);
 // Light wells beyond the lower leaves. The banks cast coherent
 // shadows across the pond floor, distinct from specular glints.
 float lower=ss(-.084f,-.192f,u+.36f*(y-.216f))*ss(.382f,.32f,y);
 float shallows=ss(.139f,.238f,y)*ss(.417f,.32f,y)*ss(-.112f,-.224f,u);
 float rainShadow=ss(.381f,.841f,.686f*shade+.443f*high+.262f*columns);
 float slant=ss(.337f,.748f,.422f*clusters+.516f*high+.247f*spine-.113f*bark);
 float clouds=ss(.384f,.724f,.443f*forest+.426f*branches+.336f*high-.097f*texture);
 float glade=ss(.069f,.018f,abs(y-.288f))*ss(.082f,-.063f,u)*ss(-.19f,-.053f,u);
 float bight=ss(.028f,-.17f,u)*ss(.14f,.223f,y)*ss(.391f,.29f,y);
 env*=1.f-clearing*(.116f*lower+.223f*shallows*(.42f-.741f*slant)+.216f*bight*(.681f-.564f*clouds));
 body*=1.f-clearing*(.283f*shallows*rainShadow+.143f*bight-.061f*lower);
 env*=mix(V(1),V(1.014f,.968f,.711f),lower*clearing);
 body*=mix(V(1),V(1.047f,.964f,.947f),lower*clearing);
 float gladeLight=aperture(-.029f,.288f,.076f,.00523f,.016f)+.674f*aperture(.031f,.302f,.061f,.00337f,-.011f);
 float flecks=aperture(-.118f,.294f,.028f,.00343f,.013f)+.714f*aperture(-.081f,.286f,.063f,.00221f,-.033f);
 env+=clearing*V(.347f,1.176f,.971f)*gladeLight*(.41f+.54f*glade)*(.241f+.721f*salt)*(.424f+.644f*clouds);
 env+=clearing*V(1.37f,2.515f,2.051f)*flecks*sq(salt)*(.223f+.791f*lightWell);
 env+=clearing*V(.07f,.311f,.264f)*glade*(.317f+.689f*clouds)*(.416f+.671f*slant);
 float atSurface=ss(.0013f,.051f,disturbance);
 focus=mix(length+min(distance,19.f)*mix(.29f,.32f,close),cam.focus,.871f+.108f*atSurface);
 float glitter=ss(.39f,.83f,volume(p*73.82f+Y*.84f*cfg.clock));
 float incidence=sat(.5f+12.f*dot(n,(-R*.48f-K*.91f).unit()));
 float rim=contrast*ss(.186f,.744f,.404f*incidence+.76f*glitter-.051f*shade);
 env+=V(.766f,.901f,.612f)*rim*(.354f+3.41f*glitter);
 body*=1.f-.154f*contrast;
 if(plates::pass==plates::Mirror)return env*f;
 if(plates::pass==plates::Sunlight)return V(.44f*pondweed::shelf.at(p-cfg.bough+ray.through*wetLength));
 if(through){
  // Beer extinction is handled in submerge(). This finite cone only
  // redistributes the surviving forward lobe around the transmitted
  // direction. Air/water highlights are not filtered a second time.
  // A clearer path keeps a greater fraction of its light in the
  // unscattered beam. Angular variance scales with particle density.
  float density=1.f-pondweed::clarity;
  float soft=.836f*(1-expf(-5.81f*density*wetLength));
  float width=.0297f*sqrtf(density)*min(.61f,wetLength)*cam.focal/(length+wetLength);
  float weight=(1.f-f)*soft;
  through->light=body*weight;
  through->weight=weight;
  through->second=weight*(sq(width)+sq(cam.coc(focus)));
 }
 if(plates::pass==plates::Through)return body*(1.f-f);
 return env*f+body*(1.f-f);
}
}
