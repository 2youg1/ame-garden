'use strict';
const $=id=>document.getElementById(id);
const data=JSON.parse($('archive').textContent);
$('archive').remove();
const frames=data.frames;
const canvas=$('world');
const gl=canvas.getContext('webgl2',{alpha:false,antialias:true,depth:true,powerPreference:'high-performance'});
const clamp=(x,a=0,b=1)=>Math.max(a,Math.min(x,b));
const plus=(a,b)=>a.map((x,i)=>x+b[i]);
const minus=(a,b)=>a.map((x,i)=>x-b[i]);
const scale=(a,s)=>a.map(x=>x*s);
const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
const ui={lang:'zh',mode:0,index:data.start,angle:-.61,tilt:.31,zoom:1,pan:[0,0,0],spin:false,play:false,cut:0};
const keys={
 zh:{
  skin:'液面',markers:'粒子',cross:'剖面',chapter:'03 ／ 雨落石径',heading:'水冠',speed:'粒子速度',depth:'剖切位置',
  hint:'拖动旋转　·　滚轮缩放　·　双击对焦',spin:'环绕',home:'复位',about:'雨滴入水',opening:'载入水面…',
  p1:'这滴水在浅水里撞出一圈薄膜。拖动时间轴，可以看薄膜向外翻卷、开孔，然后拉成细丝。时间按模拟时钟标注，逐张播放保留下来的样本。静水面为高度零。',
  p2:'液面来自三维粒子网格模拟。这里显示高于 {cut} 毫米的水冠，粒子颜色表示速度。剖面沿当前视线切开网格，在切口附近显示液体粒子。下方的水池和独立飞沫已隐藏。',
  p3:'粒子网格间距 {h} 毫米。查看器将坐标量化到 0.001 毫米。查看器结合庭园环境和摄影棚条形光源，用实时双面折射近似呈现水滴，复杂的多次反射和离屏光路只在影片的离线追踪器中计算。',
  keys:'左右方向键逐张查看，空格播放或暂停。按住 Shift 拖动可平移，按 R 复位。手机可双指缩放。',faces:' 个三角面',points:' 个液体粒子',
  err:'需要支持 WebGL 2 和解压缩的现代浏览器。',t:'模拟时刻',go:'播放',pause:'暂停'
 },
 en:{
  skin:'Surface',markers:'Particles',cross:'Section',chapter:'03 / STONE PATH',heading:'Rain crown',speed:'Particle speed',depth:'Section',hint:'Drag to orbit  ·  Scroll to zoom  ·  Double-click to focus',spin:'Orbit',home:'Reset',about:'A drop of rain',opening:'Loading surface…',
  p1:'An oblique drop spreads into a thin sheet. Scrub to watch the rim roll out, perforate and pull into filaments. The clock uses physical milliseconds. Playback steps through the stored samples. The undisturbed surface is at zero height.',
  p2:'The liquid comes from a three-dimensional particle-grid simulation. The viewer isolates the crown above {cut} mm. Particle colour encodes speed. Section mode cuts along the viewing direction and reveals markers near the plane. The underlying pool and detached spray are hidden.',
  p3:'The simulation pitch is {h} mm. The viewer quantises positions to 0.001 mm. The interactive shader uses a garden light probe, studio lights and two surface intersections to approximate refraction. The film’s offline tracer handles multiple bounces and off-screen paths.',
  keys:'Left and right step through the samples. Space toggles playback. Shift-drag to pan, pinch to zoom, or press R to reset.',faces:' triangles',points:' liquid markers',err:'Open in a browser with WebGL 2 and DecompressionStream support.',t:'Simulation time',go:'Play',pause:'Pause'
 }
};
async function inflate(payload){
 const packed=atob(payload),bytes=new Uint8Array(packed.length);
 for(let i=0;i<packed.length;i++)bytes[i]=packed.charCodeAt(i);
 const stream=new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
 return new Uint8Array(await new Response(stream).arrayBuffer());
}
function unpack(info,raw){
 let pos=0;
 function deltas(n,bytes){
  const values=new Int32Array(n);
  for(let j=0;j<bytes;j++)for(let i=0;i<n;i++)values[i]|=raw[pos++]<<(j*8);
  return values;
 }
 function decodePositions(n){
  const p=deltas(n*3,2),xyz=new Int16Array(n*3);
  for(let axis=0;axis<3;axis++){
   let u=0;
   for(let i=0;i<n;i++){
    u=(u+p[axis*n+i])&65535;
    xyz[3*i+axis]=u;
   }
  }
  return xyz;
 }
 const mesh=decodePositions(info.verts);
 const norms=new Int8Array(info.verts*2);
 for(let j=0;j<2;j++)for(let i=0;i<info.verts;i++)norms[2*i+j]=raw[pos++];
 const tris=deltas(info.tris*3,info.indexSize);
 let acc=0;
 for(let j=0;j<tris.length;j++){
  acc+=info.indexSize===2?(tris[j]<<16)>>16:tris[j];
  if(acc<0||acc>=info.verts)throw new Error('Invalid face');
  tris[j]=acc;
 }
 const markers=decodePositions(info.count);
 if(pos+info.count!==raw.length)throw new Error('Truncated particle stream');
 return {mesh,norms,tris,markers,speed:raw.slice(pos)};
}
function program(v,f){
 const p=gl.createProgram();
 function shader(type,code){
  const s=gl.createShader(type);
  gl.shaderSource(s,'#version 300 es\nprecision highp float;\nprecision highp int;\n'+code);
  gl.compileShader(s);
  if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw new Error(gl.getShaderInfoLog(s));
  gl.attachShader(p,s);
  gl.deleteShader(s);
 }
 shader(gl.VERTEX_SHADER,v);shader(gl.FRAGMENT_SHADER,f);
 gl.linkProgram(p);
 if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw new Error(gl.getProgramInfoLog(p));
 const locations={};
 for(let i=0;i<gl.getProgramParameter(p,gl.ACTIVE_UNIFORMS);i++){
  const u=gl.getActiveUniform(p,i);
  locations[u.name]=gl.getUniformLocation(p,u.name);
 }
 return {p,l:locations};
}
const common=`
uniform vec3 eye;
uniform mat3 basis;
uniform vec2 lens;
uniform vec2 pixel;
uniform float low;
uniform float edge;
uniform int mode;
vec4 project(vec3 p){
 vec3 q=transpose(basis)*(p-eye);
 float z=-q.z;
 return vec4(q.xy*lens,1.002002*z-.4004004,z);
}
float clipDistance(vec3 p){return dot(basis[2],p)-edge;}
`;
const vertex=common+`
layout(location=0)in vec3 xyz;
layout(location=1)in vec2 oct;
out vec3 normal;
out vec3 point;
void main(){
 point=xyz*.001;
 normal=vec3(oct,1.-abs(oct.x)-abs(oct.y));
 if(normal.z<0.)normal.xy=(1.-abs(normal.yx))*mix(vec2(-1.),vec2(1.),step(vec2(0.),normal.xy));
 normal=normalize(normal);
 gl_Position=project(point);
}
`;
const farFace=common+`
in vec3 normal;
in vec3 point;
out vec4 result;
void main(){
 if(point.y<low||(mode==2&&clipDistance(point)>0.))discard;
 result=vec4(normalize(normal)*.5+.5,1.);
}
`;
const front=common+`
uniform highp sampler2D exits;
uniform highp sampler2D depth;
uniform highp sampler2D sky;
uniform bool haveSky;
in vec3 normal;
in vec3 point;
out vec4 result;
const float ior=1.3338;
const vec3 white=vec3(1.,.997,.925);
float F(vec3 v,vec3 n,float eta){
 float c=clamp(-dot(v,n),0.,1.);
 float k=1.-eta*eta*(1.-c*c);
 if(k<=0.)return 1.;
 float t=sqrt(k);
 float a=(eta*c-t)/(eta*c+t);
 float b=(c-eta*t)/(c+eta*t);
 return .5*(a*a+b*b);
}
float spot(vec3 d,vec3 aim,vec3 x,vec2 width){
 vec3 z=normalize(aim),u=normalize(cross(z,x));
 vec2 m=vec2(dot(d,u),dot(d,cross(u,z)))/width;
 return smoothstep(.05,.75,dot(d,z))*exp(-dot(m,m));
}
vec3 light(vec3 v){
 vec3 d=normalize(v);
 vec2 uv=vec2(atan(d.z,d.x)*.15915494+.5,asin(clamp(d.y,-1.,1.))*.31830989+.5);
 vec3 view=haveSky?texture(sky,uv).rgb:mix(vec3(.032,.144,.118),vec3(.89,1.7,1.81),smoothstep(.1,.69,d.y));
 // The bottom hemisphere is a bed of dark stones. Let its central
 // part fall away as in a backlit dark-field tank. Studio cards are
 // evaluated in the same spherical space for both water interfaces.
 float bed=1.-smoothstep(-.51,-.12,d.y);
 vec3 colour=view*vec3(.34,.86,1.11)*mix(1.,.33,bed);
 colour+=vec3(.24,.63,.71)*pow(max(0.,dot(d,normalize(vec3(-.89,-.27,.53)))),84.)*.28;
 colour+=vec3(.065,.194,.285)*smoothstep(-.15,.37,d.y);
 colour+=vec3(.13,.44,.49)*exp(-16.*abs(d.y-.12));
 colour+=vec3(.65,1.,.96)*18.*spot(d,vec3(-.96,.43,.39),vec3(0,1,0),vec2(.64,.097));
 colour+=white*79.*spot(d,vec3(-.94,.48,.37),vec3(0,1,0),vec2(.21,.013));
 colour+=vec3(.48,.77,1.)*13.*spot(d,vec3(.86,.56,.08),vec3(0,1,0),vec2(.11,.29));
 colour+=vec3(.56,.98,1.)*6.*spot(d,vec3(.324,.12,-.782),vec3(0,1,0),vec2(.65,.041));
 colour+=white*17.*spot(d,vec3(-.02,.44,.938),vec3(0,1,0),vec2(.36,.021));
 colour+=vec3(.52,.89,1.)*39.*spot(d,vec3(.275,.13,.918),vec3(0,1,0),vec2(.043,.46));
 colour+=white*78.*spot(d,vec3(-.46,.19,-.87),vec3(0,1,0),vec2(.13,.57));
 colour+=vec3(.48,.92,1.)*3.7*spot(d,vec3(-.81,-.091,.52),vec3(0,1,0),vec2(.53,.073));
 colour+=white*37.*spot(d,vec3(.93,.24,-.28),vec3(0,1,0),vec2(.042,.58));
 colour+=vec3(.61,.91,1.)*6.*spot(d,vec3(-.21,.85,.59),vec3(0,1,0),vec2(1.06,.18));
 return colour;
}
vec3 film(vec3 c){
 c=max(c,vec3(0.));
 return pow(c/(c+vec3(.92)),vec3(.46));
}
bool exitRay(vec3 v,out vec3 n,out float size){
 size=.32;n=vec3(0.,1.,0.);
 vec2 uv=gl_FragCoord.xy*pixel;
 float start=dot(eye-point,basis[2]);
 float slope=-dot(v,basis[2]);
 if(slope<.012)return false;
 float len=0.;
 for(int i=0;i<4;i++){
  if(any(lessThan(uv,vec2(0.)))||any(greaterThan(uv,vec2(1.))))return false;
  float z=texture(depth,uv).r;
  if(z>=1.)return false;
  float next=(.2002002/(1.001001-z)-start)/slope;
  if(next<=0.||next>=4.5)return false;
  len=mix(len,next,i==0?1.:.64);
  vec4 p=project(point+len*v);
  uv=.5+.5*p.xy/p.w;
 }
 if(any(lessThan(uv,vec2(0.)))||any(greaterThan(uv,vec2(1.))))return false;
 vec4 stored=texture(exits,uv);
 if(stored.a<.98)return false;
 n=-normalize(stored.xyz*2.-1.);
 size=len;
 return dot(n,v)<-.003;
}
void main(){
 float side=clipDistance(point);
 if(point.y<low||(mode==2&&side>0.))discard;
 vec3 d=normalize(point-eye);
 vec3 n=normalize(normal);
 if(dot(d,n)>0.)n=-n;
 vec3 into=refract(d,n,1./ior);
 vec3 farN=-n;
 float thickness=.34;
 bool hit=exitRay(into,farN,thickness);
 float f=F(d,n,1./ior);
 vec3 env=light(reflect(d,n));
 vec3 transmitted=light(into);
 if(hit){
  float farF=F(into,farN,ior);
  vec3 outRay=refract(into,farN,ior);
  vec3 internal=light(reflect(into,farN));
  transmitted=(farF>.999?internal:mix(light(outRay),internal,farF));
 }
 vec3 absorption=exp(-vec3(.165,.055,.026)*thickness);
 vec3 through=transmitted*absorption*vec3(.47,.78,.97);
 through+=vec3(.012,.046,.052)*(1.-absorption);
 vec3 c=mix(through,env,f)+vec3(.002,.009,.013);
 if(mode==2){
  c=c*.13+vec3(.012,.054,.059);
  c=mix(c,vec3(.89,.94,.54),exp(15.*side));
 }
 result=vec4(film(c),1);
}
`;

const particle=common+`
layout(location=0)in vec3 xyz;
layout(location=1)in float velocity;
out float speed;
out float h;
void main(){
 vec3 p=xyz*.001;
 gl_Position=project(p);
 speed=velocity*.025;
 h=clipDistance(p);
 gl_PointSize=clamp(lens.y*.061/(pixel.y*max(.1,gl_Position.w)),1.38,64.);
 if(mode==2&&abs(h)>.42)gl_Position=vec4(-3,0,0,1);
}
`;
const bead=common+`
in float speed;
in float h;
out vec4 result;
void main(){
 vec2 p=gl_PointCoord*2.-1.;
 float r=dot(p,p);
 if(r>1.)discard;
 vec3 n=vec3(p.x,-p.y,sqrt(1.-r));
 float s=clamp(speed*.25,0.,1.);
 vec3 a=mix(vec3(.249,.608,.796),vec3(.35,.925,.84),min(1.,s*2.));
 vec3 c=mix(a,vec3(1.,.956,.66),max(0.,s*2.-1.));
 float k=.66+.34*dot(n,vec3(-.37,.54,.754));
 if(mode==2)k*=.84+.16*clamp(h/.42+1.,0.,1.);
 result=vec4(k*c,1.);
}
`;
const room=`
out vec2 screen;
void main(){
 screen=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
 gl_Position=vec4(screen,0,1);
}
`;
const studio=`
in vec2 screen;
uniform vec2 pixel;
out vec4 result;
float spot(vec2 p,vec2 center,float fall){
 vec2 q=p-center;
 return exp(-dot(q,q)*fall);
}
float hash(vec2 x){return fract(52.982*fract(dot(x,vec2(.06711056,.00583715))));}
void main(){
 vec2 p=screen;
 p.x*=pow(pixel.y/pixel.x,.43);
 vec3 c=vec3(.027,.093,.121);
 c+=vec3(.018,.077,.062)*spot(p,vec2(-1.,.5),1.85);
 c+=vec3(.013,.069,.081)*spot(p,vec2(.98,.37),1.3);
 c+=vec3(.024,.069,.058)*spot(p,vec2(.13,.15),1.4);
 c+=vec3(.032,.044,.016)*spot(p,vec2(.66,.46),3.);
 c+=vec3(.016,.024,.016)*spot(p,vec2(-.2,-.48),15.);
 c*=1.-.17*dot(screen,screen);
 result=vec4(c+(hash(gl_FragCoord.xy)-.5)*.005,1.);
}
`;
const aux={};
const loaded=new Map(),pending=new Map();
const ranges=frames.reduce((r,f)=>r.map((v,j)=>v.map((x,i)=>j?Math.max(x,f.box[j][i]):Math.min(x,f.box[j][i]))),frames[0].box);
const span=minus(ranges[1],ranges[0]);
const width=Math.max(span[0],span[2]);
const source=scale(plus(...ranges),.5);
const first=frames[0].time;
const duration=frames.at(-1).time-first;
const locationOf=f=>duration>0?(f.time-first)/duration:0;
const fmt=value=>value.toLocaleString(ui.lang==='zh'?'zh-CN':'en-US');
let pose,displayed=-1,activeId=0,ready=false,failed=false,update=0;
function format(key){
 return keys[ui.lang][key].replace('{cut}',data.cut).replace('{h}',frames[0].h.toFixed(4));
}
function refresh(){
 const f=frames[ui.index],pct=locationOf(f);
 const lang=keys[ui.lang];
 $('time').textContent=f.time.toFixed(3);
 $('index').textContent=String(ui.index+1).padStart(2,'0')+' / '+frames.length;
 const label=ui.mode===1?fmt(f.count)+lang.points:fmt(f.tris)+lang.faces;
 $('counter').textContent=label;
 $('clock').value=Math.round(10000*pct);
 $('clock').setAttribute('aria-valuetext',f.time.toFixed(3)+' ms');
 $('progress').style.width=(pct*100)+'%';
 Array.from($('marks').children).forEach((m,j)=>m.classList.toggle('current',j===ui.index));
 $('prev').disabled=ui.index===0;
 $('next').disabled=ui.index+1===frames.length;
 $('play').setAttribute('aria-pressed',String(ui.play));
 $('play').setAttribute('aria-label',ui.play?lang.pause:lang.go);
 $('playShape').setAttribute('d',ui.play?'M6 5h4v14H6zM14 5h4v14h-4z':'M7 4 20 12 7 20Z');
 $('spin').setAttribute('aria-pressed',String(ui.spin));
 $('speed').hidden=ui.mode===0;
 $('plane').hidden=ui.mode!==2;
 $('cutLabel').textContent=(ui.cut*width*.56).toFixed(2)+' mm';
 document.querySelectorAll('[data-layer]').forEach(b=>b.setAttribute('aria-pressed',String(+b.dataset.layer===ui.mode)));
}
function translate(){
 document.documentElement.lang=ui.lang==='zh'?'zh-Hans':'en';
 for(const el of document.querySelectorAll('[data-i]'))el.textContent=format(el.dataset.i);
 $('language').textContent=ui.lang==='zh'?'EN':'中';
 $('clock').setAttribute('aria-label',format('t'));
 refresh();
}
function view(){
 const az=ui.angle,el=ui.tilt,a=canvas.width/canvas.height;
 const eyeDir=[Math.cos(az)*Math.cos(el),Math.sin(el),Math.sin(az)*Math.cos(el)];
 const right=[Math.sin(az),0,-Math.cos(az)];
 const up=[-Math.cos(az)*Math.sin(el),Math.cos(el),-Math.sin(az)*Math.sin(el)];
 const lens=[3.8/a,3.8];
 const small=canvas.clientWidth<=620;
 const aperture=Math.max((span[1]+width*.24)/(small?.48:.623),width/(a*(small?.88:.69)));
 const dist=clamp(.5*aperture*lens[1]/ui.zoom,2.,155.);
 const unit=2*dist/lens[1]/canvas.clientHeight;
 const margin=small?0:Math.min(126,canvas.clientWidth*.062)*unit;
 const drop=small?-.027*unit*canvas.clientHeight:.077*unit*canvas.clientHeight;
 const centre=minus(plus(source,ui.pan),plus(scale(right,margin),scale(up,drop)));
 const eye=plus(centre,scale(eyeDir,dist));
 const scaleNumber=[.05,.1,.2,.5,1,2,5,10,20,50,100].find(v=>v/unit>=(small?30:53))||100;
 $('metric').textContent=scaleNumber+' mm';
 $('ruler').style.width=(scaleNumber/unit)+'px';
 pose={right,up,eyeDir,eye,lens,dist,unit,edge:dot(source,eyeDir)+ui.cut*width*.56};
}
function apply(p){
 gl.useProgram(p.p);
 const l=p.l;
 if(l.pixel)gl.uniform2f(l.pixel,1/canvas.width,1/canvas.height);
 if(l.basis)gl.uniformMatrix3fv(l.basis,false,[...pose.right,...pose.up,...pose.eyeDir]);
 if(l.eye)gl.uniform3fv(l.eye,pose.eye);
 if(l.lens)gl.uniform2fv(l.lens,pose.lens);
 if(l.low)gl.uniform1f(l.low,data.cut);
 if(l.edge)gl.uniform1f(l.edge,pose.edge);
 if(l.mode)gl.uniform1i(l.mode,ui.mode);
}


function texture(unit,filter=gl.NEAREST){
 const t=gl.createTexture();
 gl.activeTexture(gl.TEXTURE0+unit);
 gl.bindTexture(gl.TEXTURE_2D,t);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,filter);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,filter);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,unit===2?gl.REPEAT:gl.CLAMP_TO_EDGE);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
 return t;
}
function target(w,h){
 const t=gl.TEXTURE_2D,f=gl.FRAMEBUFFER;
 gl.bindFramebuffer(f,aux.fbo);
 gl.activeTexture(gl.TEXTURE0);
 gl.texImage2D(t,0,gl.DEPTH_COMPONENT24,w,h,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
 gl.framebufferTexture2D(f,gl.DEPTH_ATTACHMENT,t,aux.depth,0);
 gl.activeTexture(gl.TEXTURE1);
 gl.texImage2D(t,0,gl.RGBA8,w,h,0,gl.RGBA,gl.UNSIGNED_BYTE,null);
 gl.framebufferTexture2D(f,gl.COLOR_ATTACHMENT0,t,aux.exits,0);
 if(gl.checkFramebufferStatus(f)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Could not allocate depth target');
 gl.bindFramebuffer(f,null);
}
function vertexArray(coordinates,extra,kind,n,unit,index){
 const a=gl.createVertexArray();
 gl.bindVertexArray(a);
 function attribute(slot,data,components,type,normalise){
  const buffer=gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
  gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
  gl.enableVertexAttribArray(slot);
  gl.vertexAttribPointer(slot,components,type,normalise,0,0);
  return buffer;
 }
 const buffers=[attribute(0,coordinates,3,gl.SHORT,false),attribute(1,extra,n,kind,unit)];
 if(index){
  const b=gl.createBuffer();
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,b);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,index,gl.STATIC_DRAW);
  buffers.push(b);
 }
 gl.bindVertexArray(null);
 return {a,buffers};
}
function replace(v){
 for(const key of ['mesh','markers']){
  if(!aux[key])continue;
  gl.deleteVertexArray(aux[key].a);
  for(const b of aux[key].buffers)gl.deleteBuffer(b);
 }
 aux.mesh=vertexArray(v.mesh,v.norms,gl.BYTE,2,true,v.tris);
 aux.markers=vertexArray(v.markers,v.speed,gl.UNSIGNED_BYTE,1,false);
}
function paint(){
 if(!ready||displayed<0||failed)return;
 const rect=canvas.getBoundingClientRect();
 const ratio=Math.min(devicePixelRatio||1,2,Math.sqrt(4500000/Math.max(1,rect.width*rect.height)));
 const w=Math.max(2,Math.round(rect.width*ratio)),h=Math.max(2,Math.round(rect.height*ratio));
 if(canvas.width!==w||canvas.height!==h||!aux.valid){
  canvas.width=w;canvas.height=h;
  target(w,h);
  aux.valid=true;
 }
 view();
 const info=frames[displayed];
 gl.viewport(0,0,w,h);
 gl.clearColor(0,0,0,0);
 gl.bindVertexArray(aux.mesh.a);
 if(ui.mode!==1){
  gl.enable(gl.CULL_FACE);
  gl.cullFace(gl.FRONT);
  gl.enable(gl.DEPTH_TEST);
  gl.bindFramebuffer(gl.FRAMEBUFFER,aux.fbo);
  gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  apply(aux.far);
  gl.drawElements(gl.TRIANGLES,info.tris*3,gl.UNSIGNED_INT,0);
 }
 gl.bindFramebuffer(gl.FRAMEBUFFER,null);
 gl.disable(gl.CULL_FACE);
 gl.disable(gl.DEPTH_TEST);
 gl.clear(gl.DEPTH_BUFFER_BIT);
 gl.bindVertexArray(null);
 apply(aux.studio);
 gl.drawArrays(gl.TRIANGLES,0,3);
 gl.enable(gl.DEPTH_TEST);
 if(ui.mode!==1){
  gl.enable(gl.CULL_FACE);
  gl.cullFace(gl.BACK);
  gl.bindVertexArray(aux.mesh.a);
  apply(aux.front);
  gl.drawElements(gl.TRIANGLES,info.tris*3,gl.UNSIGNED_INT,0);
 }
 if(ui.mode!==0){
  gl.disable(gl.CULL_FACE);
  gl.bindVertexArray(aux.markers.a);
  apply(aux.particle);
  gl.drawArrays(gl.POINTS,0,info.count);
 }
 gl.bindVertexArray(null);
}
function draw(){
 if(!update&&!failed)update=requestAnimationFrame(()=>{update=0;paint()});
}
function fail(e){
 failed=true;
 console.error(e);
 $('busy').textContent=format('err');
 $('busy').hidden=false;
}
async function decode(i){
 if(loaded.has(i))return loaded.get(i);
 if(pending.has(i))return pending.get(i);
 const promise=inflate(frames[i].payload).then(raw=>{
  const v=unpack(frames[i],raw);
  loaded.set(i,v);
  pending.delete(i);
  while(loaded.size>5)loaded.delete(loaded.keys().next().value);
  return v;
 });
 pending.set(i,promise);
 return promise;
}
let playTimer;
function schedule(){
 clearTimeout(playTimer);
 if(ui.play){
  const next=(ui.index+1)%frames.length;
  const delay=next===0?700:Math.max(90,540*(frames[next].time-frames[ui.index].time));
  playTimer=setTimeout(()=>choose(next),delay);
 }
}
async function choose(i){
 if(failed)return;
 const request=++activeId;
 const index=clamp(i,0,frames.length-1);
 ui.index=index;
 refresh();
 if(!ready)return;
 try{
  const decoded=await decode(index);
  if(request!==activeId)return;
  replace(decoded);
  displayed=index;
  draw();
  $('busy').hidden=true;
  schedule();
  if(index+1<frames.length)decode(index+1).catch(fail);
 }catch(e){fail(e)}
}
function playing(flag){
 ui.play=flag&&frames.length>1;
 refresh();
 schedule();
}
function select(i){playing(false);choose(i)}
let spinFrame,previous;
function spinning(flag){
 ui.spin=flag;
 cancelAnimationFrame(spinFrame);
 previous=performance.now();
 function tick(t){
  if(!ui.spin||failed)return;
  ui.angle+=Math.min(66,t-previous)*.00032;
  previous=t;
  paint();
  spinFrame=requestAnimationFrame(tick);
 }
 if(flag)spinFrame=requestAnimationFrame(tick);
 refresh();
}
function home(){
 spinning(false);
 ui.angle=-.61;ui.tilt=.31;ui.pan=[0,0,0];ui.zoom=1;
 ui.cut=0;
 $('cut').value=0;
 refresh();draw();
}
function move(x,y){
 if(!pose)return;
 ui.pan=plus(ui.pan,plus(scale(pose.right,-x*pose.unit),scale(pose.up,y*pose.unit)));
 const limit=width*1.3;
 ui.pan=ui.pan.map(v=>clamp(v,-limit,limit));
 draw();
}
function zoom(factor){
 ui.zoom=clamp(ui.zoom*factor,.5,15.);
 draw();
}


function controls(){
 for(const f of frames){
  const mark=document.createElement('span');
  mark.style.left=locationOf(f)*100+'%';
  $('marks').append(mark);
 }
 const held=new Map();
 const length=()=>{
  const [a,b]=Array.from(held.values());
  return Math.hypot(b.x-a.x,b.y-a.y);
 };
 canvas.addEventListener('pointerdown',e=>{
  if(e.button!==0&&e.button!==1)return;
  spinning(false);
  canvas.setPointerCapture(e.pointerId);
  held.set(e.pointerId,{x:e.clientX,y:e.clientY});
 });
 canvas.addEventListener('pointermove',e=>{
  const p=held.get(e.pointerId);
  if(!p)return;
  const x=e.clientX-p.x,y=e.clientY-p.y;
  const old=held.size===2?length():0;
  p.x=e.clientX;p.y=e.clientY;
  if(held.size===2){
   zoom(length()/Math.max(2,old));
   move(.5*x,.5*y);
  }else if(e.shiftKey||(e.buttons&4)){
   move(x,y);
  }else {
   ui.angle-=x*.006;
   ui.tilt=clamp(ui.tilt+y*.006,-1.5,1.5);
   draw();
  }
 });
 for(const key of ['pointercancel','lostpointercapture','pointerup'])
  canvas.addEventListener(key,e=>held.delete(e.pointerId));
 canvas.addEventListener('wheel',e=>{
  e.preventDefault();
  zoom(Math.exp(-clamp(e.deltaY*(e.deltaMode===0?.0012:.032),-.45,.45)));
 },{passive:false});
 canvas.addEventListener('dblclick',e=>{
  const r=canvas.getBoundingClientRect();
  move(r.width*.5-e.clientX+r.left,r.height*.5-e.clientY+r.top);
  zoom(1.8);
 });
 for(const button of document.querySelectorAll('[data-layer]')){
  button.onclick=()=>{ui.mode=+button.dataset.layer;refresh();draw()};
 }
 $('cut').oninput=e=>{ui.cut=+e.target.value/1000;refresh();draw()};
 $('clock').oninput=e=>{
  const v=Number(e.target.value)/10000;
  let nearest=0;
  frames.forEach((f,j)=>{
   if(Math.abs(locationOf(f)-v)<Math.abs(locationOf(frames[nearest])-v))nearest=j;
  });
  select(nearest);
 };
 $('prev').onclick=()=>select(ui.index-1);
 $('next').onclick=()=>select(ui.index+1);
 $('play').onclick=()=>playing(!ui.play);
 $('home').onclick=home;
 $('spin').onclick=()=>spinning(!ui.spin);
 $('language').onclick=()=>{ui.lang=ui.lang==='zh'?'en':'zh';translate()};
 $('info').onclick=()=>{playing(false);spinning(false);$('detail').showModal()};
 $('dismiss').onclick=()=>$('detail').close();
 $('detail').addEventListener('click',e=>{
  if(e.target===$('detail')){
   const r=e.target.getBoundingClientRect();
   if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)e.target.close();
  }
 });
 window.addEventListener('keydown',e=>{
  if(e.ctrlKey||e.metaKey||e.altKey||$('detail').open)return;
  if(e.target===$('cut')&&e.key.startsWith('Arrow'))return;
  if(e.key==='ArrowLeft')select(ui.index-1);
  else if(e.key==='ArrowRight')select(ui.index+1);
  else if(e.code==='Space'&&e.target.tagName!=='BUTTON')playing(!ui.play);
  else if(e.key.toLowerCase()==='r')home();
  else return;
  e.preventDefault();
 });
 window.addEventListener('resize',draw);
 document.addEventListener('visibilitychange',()=>{
  if(document.hidden){playing(false);spinning(false)}
 });
}
async function start(){
 if(!gl||typeof DecompressionStream==='undefined')throw Error('WebGL2 or DecompressionStream unavailable');
 controls();
 translate();
 aux.studio=program(room,studio);
 aux.far=program(vertex,farFace);
 aux.front=program(vertex,front);
 aux.particle=program(particle,bead);
 aux.depth=texture(0);
 aux.exits=texture(1);
 aux.fbo=gl.createFramebuffer();
 aux.sky=texture(2,gl.LINEAR);
 const t=gl.TEXTURE_2D;
 if(data.sky){
  const raw=await inflate(data.sky);
  const pixels=new Float32Array(raw.length);
  for(let i=0;i<pixels.length;i+=4){
   const f=raw[i+3]?2**(raw[i+3]-136):0;
   for(let c=0;c<3;c++)pixels[i+c]=raw[i+c]*f;
   pixels[i+3]=1;
  }
  gl.texImage2D(t,0,gl.RGBA16F,1024,512,0,gl.RGBA,gl.FLOAT,pixels);
 }else gl.texImage2D(t,0,gl.RGBA,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array(4));
 gl.useProgram(aux.front.p);
 for(const [name,id] of [['depth',0],['exits',1],['sky',2],['haveSky',data.sky?1:0]])
  gl.uniform1i(aux.front.l[name],id);
 delete data.sky;
 canvas.addEventListener('webglcontextlost',e=>{
  e.preventDefault();
  fail(Error('Graphics context lost. Reload to resume.'));
 });
 ready=true;
 await choose(ui.index);
}
start().catch(fail);

