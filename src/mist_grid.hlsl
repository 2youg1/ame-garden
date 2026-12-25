// The 18 depth slices and five samples per interval match shafts.h.
// One lane owns a column, including its prefix integral.
cbuffer Grid : register(b0){uint width,height,stride,pad;};
StructuredBuffer<float4> camera:register(t1);
RWStructuredBuffer<float> cells:register(u0);
float jitter(uint2 xy){
    uint x=xy.x*0x9e3779b9u+xy.y*0x75a423d3u;
    uint s=x*747796405u+2891336453u;
    uint w=((s>>((s>>28)+4))^s)*277803737u;
    return (((w>>22)^w)>>8)*(1./16777216.);
}
float visible(float3 p){
    float3 q=p-vec(0);
    int size=int(leafData[3]);
    int2 xy=int2(floor(float2(dot(q,vec(4)),dot(q,vec(8)))+.5*size));
    if(any(xy<0)||any(xy>=size))return 1;
    float delta=leafData[idx(11)+xy.y*size+xy.x]-(dot(q,vec(12))+.026);
    return saturate(1-delta/.0261);
}
[numthreads(8,8,1)]
void MistGrid(uint3 id:SV_DispatchThreadID){
    if(id.x>=width||id.y>=height)return;
    float4 eye=camera[0],axis=camera[1],right=camera[2],up=camera[3],sun=camera[4];
    float2 xy=id.xy*stride+.5;
    float3 d=axis.xyz*eye.w+right.xyz*(xy.x-.5*axis.w)+up.xyz*(.5*right.w-xy.y);
    d/=dot(d,axis.xyz);
    uint base=(id.y*width+id.x)*18;
    float seed=jitter(id.xy),sum=0;
    cells[base]=0;
    [loop]for(uint k=1;k<18;k++){
        [loop]for(uint j=0;j<5;j++){
            float t=(k-1+(j+seed)/5.)/17.;
            float dist=t*t*43;
            float3 p=eye.xyz+d*dist;
            float vis=visible(p);
            if(vis<=0)continue;
            float band=ramp(.12,.81,p.y)*ramp(5.1,1.16,p.y);
            float mist=noise2(float2(.61*p.x+.28*p.z-.076*up.w,1.47*p.y-.28*p.z));
            float3 foot=p-sun.xyz*(p.y/sun.y);
            float2 a=foot.xz*float2(.73,.77)-up.w*float2(.063,.024);
            float2 b=float2(-a.y,a.x);
            float cut=.56*noise2(a)+.27*noise2(1.8*a+1.11*b)+.17*noise2(2.35*a-3.9*b);
            float clear=ramp(.539,.737,cut+.091*(mist-.5));
            float density=.34+band*(.091+.371*mist+clear*(.74+2.54*mist));
            float3 g=p*.41+up.w*.034;
            float grain=noise2(g.xz+g.y*float2(.847,.314));
            sum+=exp(-dist*sun.w*1.5)*density*vis*(.49+.93*grain)*t;
        }
        cells[base+k]=sum*(86./85.);
    }
}
