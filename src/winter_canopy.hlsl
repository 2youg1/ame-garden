// Shot 21 CANOPY. Shares the snow table and the foliage triangle layout.
// Header words 53..56 hold group offset/count, shadow bias and mirror enable.
// Approximate the footprint for reflections with distance from the camera.
#define FOLIAGE_CLOSEST 1
static const float2 taps[8]={float2(-.64,.22),float2(.12,.81),float2(.76,-.36),float2(-.71,-.54),
                              float2(.31,.13),float2(-.13,-.07),float2(.82,.62),float2(-.05,-.82)};
float sunlight(float3 p){
    float3 v=p-vec(0);
    float2 xy=float2(dot(v,vec(4)),dot(v,vec(8)));
    bool outer=max(abs(xy.x),abs(xy.y))>table[3]*.5-4.4;
    uint base=outer?16:0;
    float bias=outer?max(.093,table[55]*2.6):table[55];
    float width=outer?2.4*.49:2.4;
    float3 q=p-vec(base);
    uint size=uint(table[base+3]);
    xy=float2(dot(q,vec(base+4)),dot(q,vec(base+8)))+(size-1)*.5;
    if(any(xy<width+1)||any(xy>size-width-2))return 1;
    float z=dot(q,vec(base+12))+bias,total=0;
    [unroll]for(int i=0;i<8;i++){
        uint2 uv=uint2(xy+taps[i].yx*width+.5);
        total+=saturate(1-(table[idx(base+11)+uv.y*size+uv.x]-z)/(bias+.0005));
    }
    return total*.125;
}
bool leafColor(uint inst,uint prim,float2 uv,float3x4 inverse,float3 p,float3 d,bool mirror,out float3 rgb){
    rgb=0;
    if(mirror && table[56]==0)return false;
    if(inst>=idx(54))return false;
    uint group=idx(53)+inst*5;
    uint base=idx(group);
    if(!base)return false;
    uint local=prim-idx(base);
    if(local>=idx(base+1))return false;
    uint f=idx(base+2+local);
    if(!f)return false;
    float3 bary=float3(1-uv.x-uv.y,uv);
    float3 n=0,params=0;float ao=0;
    [unroll]for(int j=0;j<3;j++){
        uint k=idx(f+4+j);
        n+=vec(k)*bary[j];ao+=table[k+3]*bary[j];
        params+=vec(k+4)*bary[j];
    }
    if(dot(n,n)<1.e-5)return false;
    n=normalize(mul(n,(float3x3)inverse));
    if(dot(d,n)>0)n=-n;
    float gain=table[group+4];
    float sun=params.z;
    if(gain>=0){ao*=gain;sun=-1;}
    if(sun<0)sun=sunlight(p);
    float grainWide=fb3(p*3.17f);
    float grain=nn(p*18.23f);
    float fine=nn(p*78.12f);
    float o=ramp(.01f,.73f,ao);
    float direct=ramp(-.1f,.87f,dot(n,vec(32)))*sun;
    float facing=abs(dot(n,d));
    float bundle=ramp(.21f,.69f,fb3(p*.99f)+.21f*(grainWide-.45f));
    float up=ramp(.57,.91,n.y+.35f*(grain-.51f)+.19f*(fine-.49f)+.41f*(grainWide-.51f));
    float fresh=up*(.71f+.29f*o)*ramp(.26f,.65f,grain*.33f+bundle*.37f+.37f*ao+.13f*grainWide);
    float3 snow=lerp(float3(.103f,.154f,.238f),float3(.49f,.623f,.842f),.67f*o+.13f*bundle+.16f*direct);
    snow+=float3(.51f,.52f,.59f)*direct*.54f;
    float shelter=ramp(.181f,.734f,grainWide+.362f*(bundle-.48f));
    fresh*=.317f*shelter;
    snow*=.746f;
    float pitch=length(p-center.xyz)/center.w;
    float tip=ramp(.079f,.91f,params.y);
    float young=ramp(.137f,.92f,frac(table[f+3]));
    float angle=ramp(-.421f,.879f,dot(n,float3(.477f,.79f,-.317f)));
    float side=ramp(.317f,.934f,abs(params.x));
    float detail=ramp(.025f,.0037f,pitch);
    float rib=ramp(.124f,.023f,abs(params.x))*detail;
    float channel=ramp(.004f,.074f,abs(frac(params.y*8.9f-.487f*abs(params.x))-.5f));
    float feather=(1-channel)*detail*ramp(.058f,.541f,abs(params.x))*ramp(.971f,.541f,abs(params.x));
    float cloud=ramp(.19f,.86f,.637f*bundle+.397f*grainWide+.127f*grain);
    float3 live=lerp(float3(.009f,.032f,.026f),float3(.031f,.086f,.067f),young);
    float3 older=lerp(float3(.017f,.031f,.039f),float3(.062f,.084f,.049f),young);
    float3 tissue=lerp(older,live,ramp(.041f,.397f,frac(table[f+3])));
    float3 edge=float3(.104f,.087f,.043f)*(.18f+.74f*young);
    tissue=lerp(tissue,edge,ramp(.903f,.987f,params.y)*ramp(.367f,.913f,grain));
    float sky=ramp(-.211f,.813f,reflect(d,n).y);
    float3 illumination=float3(.593f,.783f,.919f)*(.167f+.571f*o+.348f*cloud)+
    float3(.661f,.704f,.654f)*(.096f+.631f*angle+.84f*direct);
    float wax=(.026f+.247f*pow(saturate(1-facing),5))*(.123f+.9f*sky)*(.417f+.544f*o);
    float3 albedo=tissue*illumination*(.726f+.29f*tip+.167f*grain+.713f*rib+.253f*feather);
    albedo+=float3(.319f,.497f,.669f)*wax+float3(.006f,.009f,.013f)*(.21f+.89f*tip);
    albedo+=float3(.036f,.051f,.021f)*detail*(.347f*side+.69f*direct)*o;
    fresh*=.36f+.627f*ramp(.087f,.73f,n.y);

    float rim=ramp(.467f,.893f,n.y)*ramp(.169f,.71f,o);
    float drift=ramp(.437f,.76f,grainWide+.17f*grain+.141f*(bundle-.381f));
    fresh+=rim*drift*(.157f+.173f*tip);
    albedo*=float3(.837f,.913f,.914f);
    float3 color=lerp(albedo,snow,saturate(fresh))+float3(.0021f,.0043f,.011f);
    rgb=color;
    return true;
}
