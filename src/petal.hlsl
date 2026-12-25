// Shot 18. Port of nectar.h for the moving corolla. Interpolate the original
// petal UVs, never the deformed world position, to preserve material motion.
StructuredBuffer<uint> flower:register(t2);
float sq(float x){return x*x;}
float ss(float a,float b,float x){float t=saturate((x-a)/(b-a));return t*t*(3-2*t);}
float noiseAt(int2 q){return asfloat(flower[flower[1]+(q.y&511)*512+(q.x&511)]);}
float nn(float x,float y){
    float2 p=float2(x,y),a=smoothstep(0.,1.,frac(p));
    int2 q=int2(floor(p));
    return lerp(lerp(noiseAt(q),noiseAt(q+int2(1,0)),a.x),
                lerp(noiseAt(q+int2(0,1)),noiseAt(q+1),a.x),a.y);
}
uint pcg(uint x){
    uint s=x*747796405u+2891336453u;
    uint w=((s>>((s>>28)+4))^s)*277803737u;
    return (w>>22)^w;
}
float hashf(uint x){return (pcg(x)>>8)*(1./16777216.);}
float hashf(int i,int j){return hashf(uint(i)*0x9e3779b9u+uint(j)*0x75a423d3u);}
float coverage(float d,float r,float breadth,float px){
    float width=sqrt(sq(r)+sq(.434*px));
    return r/width*ss(2.07,.11,abs(d)*breadth/width);
}
struct Veins{float primary,minor,fold;};
Veins paths(float u,float v,float petal,float variant,float px){
    float breadth=.058f*.65f*(.014f+.113f*v+.358f*ss(.249f,.98f,v));
    float seed=petal*7.151f+variant*42.173f;
    float area=ss(.12f,.591f,v)*ss(.997f,.813f,v);
    if(area<.001f||px>.00161f)return (Veins)0;
    float primary=0,child=0,fold=0;
    float bow=.046f*sin(5.1f*v+.7f*seed);
    for(int i=-2;i<=2;i++){
        float phi=seed+2.39996f*i;
        float base=i*.395f+.057f*sin(phi);
        float wind=sin(4.76f*v+phi)*.049f+sin(10.7f*v-phi)*.024f;
        float axis=base+.041f*i*v+bow+wind;
        float d=u-axis;
        if(abs(d)>.51f)continue;
        float r=(.000079f+.000013f*sin(2*phi))*(1-.529f*v)+.000019f*float(i==0);
        primary=max(primary,coverage(d,r,breadth,px));
        fold+=ss(.233f,0.f,abs(d))*(.5f+.5f*cos(phi+1.7f*v));
        for(int side=1;side>=-1;side-=2){
            float branch=.317f+.163f*sin(phi+side)+.073f*side;
            if(v<=branch)continue;
            float curve=saturate((v-branch)/(.911f-branch));
            float x=.217f*curve*(1.637f-.637f*curve)+.019f*curve*sin(27.2f*v+phi);
            float y=side*d-x;
            float valve=ss(.0f,.124f,curve);
            float childValue=coverage(y,r*.627f,breadth,px);
            if(curve>.38f){
                float twig=ss(.381f,.891f,curve);
                childValue=max(childValue,coverage(y+.091f*twig,r*.316f,breadth,px)*twig);
            }
            child=max(child,childValue*valve);
        }
    }
    Veins result={primary*area,child*area,fold*area};return result;
}
// Red and purple maculae are small, discrete subepidermal patches
// fanning out along the nectar guide. The expanded tips of the lobes
// and most lower lobes are nearly clear. Widths below are in mm.
float speckle(float u,float v,int id,float px,float vein){
    if(id==2||id==3||v<.173f||v>.911f)return 0;
    float span=ss(.204f,.389f,v)*ss(.847f,.614f,v);
    float zone=ss(.814f,.259f,abs(u)+.093f*sin(17*v+5*u))*span;
    if(zone<.001f)return 0;
    float breadth=37.7f*(.014f+.113f*v+.358f*ss(.249f,.98f,v));
    float spanY=48.3f;
    float b=u-.059f*sin(8.f*v+u+id*1.917f)-.021f*sin(19*v+u*11.37f);
    float x=b/(.133f+.114f*v);
    float y=v*18.31f+.442f*sin(5.57f*b)+.112f*sin(v*37.1f);
    int col=floor(x),row=floor(y);
    float peak=0;
    for(int j=row-1;j<=row+1;j++)for(int i=col-1;i<=col+1;i++){
        uint index=pcg(uint(i)*0x61c88647u+uint(j)*0xb2774cdfu+uint(id)*1091u);
        float seed=hashf(index);
        if(seed>(id==0?.941f:id==1?.157f:.097f))continue;
        float dx=(x-(i+.127f+.776f*hashf(index+21)))*breadth*(.133f+.114f*v);
        float dy=(y-(j+.061f+.883f*hashf(index+9)))*(spanY/18.31f);
        float a=.086f+.446f*hashf(index+51);
        float r=a*(1.157f+1.673f*hashf(index+67));
        float softness=.086f+.438f*px*1000;
        float offset=dy*(.07f*b+.266f*(hashf(index+7)-.5f));
        float dist=sq((dx-offset)/(a+softness))+sq(dy/(r+softness));
        if(dist>2.3f)continue;
        float irregular=nn(dx*6.f+i*17.3f,dy*5.f+j*37.21f)-.5f;
        float amount=(.47f+.63f*hashf(index+37))*(.853f+.208f*vein);
        peak=max(peak,ss(1.17f,.153f,dist+.367f*irregular)*amount*sqrt(a/(a+softness)));
    }
    return saturate(peak*zone);
}
struct Cuticle{float papilla,edge;};
Cuticle epidermis(float u,float v,int id,float pixel){
    // Approximate a conical cell field elongated along the direction
    // of growth. Fade to its area average before cells fall subpixel.
    float shape=ss(.000115f,.000019f,pixel);
    if(shape<=0){Cuticle flatCell={.5f,.23f};return flatCell;}
    float x=419.f*u+id*76.19f+1.71f*nn(21.f*u,v*63.f);
    float y=1031.f*v+id*19.17f+2.84f*nn(37.f*u,v*41.f);
    float f=3,g=3;
    int a=floor(x),b=floor(y);
    for(int j=b-1;j<=b+1;j++)for(int i=a-1;i<=a+1;i++){
        float r=i+.087f+.826f*hashf(i,j);
        float s=j+.071f+.847f*hashf(j+91,i-713);
        float z=sq(x-r)+sq(y-s);
        if(z<f){g=f;f=z;}
        else g=min(g,z);
    }
    Cuticle result={lerp(.5f,ss(.421f,.016f,f),shape),lerp(.23f,ss(.237f,.017f,g-f),shape)};return result;
}

// 011 + 5/5/4 bits for vein paths, 5/4 for cell structure, 6 for pigment.
uint packPetal(float x,uint maximum){return uint(saturate(x)*maximum+.5);}
uint petalTag(uint instance,uint prim,float2 bary,float px){
    if(instance!=flower[0]||prim>=flower[2])return instance;
    uint k=flower[3+prim];
    if(k<=3)return instance;
    float2 a=asfloat(uint2(flower[k],flower[k+1]));
    float2 b=asfloat(uint2(flower[k+2],flower[k+3]));
    float2 c=asfloat(uint2(flower[k+4],flower[k+5]));
    precise float2 uv=a*(1-bary.x-bary.y)+b*bary.x+c*bary.y;
    float id=asfloat(flower[k+6]),variant=asfloat(flower[k+7]);
    Veins veins=paths(uv.x,uv.y,id,variant,px);
    Cuticle cells=epidermis(uv.x,uv.y,int(id),px);
    float guide=speckle(uv.x,uv.y,int(id),px,veins.primary+.67*veins.minor);
    return 0x60000000u|packPetal(veins.primary,31)|(packPetal(veins.minor,31)<<5)|
        (packPetal(veins.fold,15)<<10)|(packPetal(cells.papilla,31)<<14)|
        (packPetal(cells.edge,15)<<19)|(packPetal(guide,63)<<23);
}
