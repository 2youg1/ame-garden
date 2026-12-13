// No fetches, dependencies or remote shaders. All coordinates in metres.
const $ = id => document.getElementById(id);
const all = query => Array.from(document.querySelectorAll(query));
const canvas = $('gl'), busy = $('busy');
const gl = canvas.getContext('webgl2', { alpha:false, antialias:true, powerPreference:'low-power' });
const ui = { lang:0, preset:0, layer:0, roof:true, clip:true };
const titles = [
  ['HIP ROOF','四坡屋面','Hipped roof'],
  ['AZUMAYA','梁架与座椅','Timberwork'],
  ['WATERCOURSE','桥与水际','Stream crossing'],
  ['GARDEN','林冠与地形','Canopy and terrain']
];
// Azimuth is clockwise viewed from the south. Elevation is in radians.
const presets = [
  { target:[0,2.34,0], yaw:.955, pitch:.53, span:6.46 },
  { target:[-.08,2.27,.0], yaw:1.255, pitch:.067, span:4.76 },
  { target:[10.42,.54,-.60], yaw:2.08, pitch:.346, span:5.42 },
  { target:[-2.50,2.81,-11.42], yaw:.415, pitch:.715, span:83.0 }
];
const add=(a,b)=>a.map((v,i)=>v+b[i]);
const sub=(a,b)=>a.map((v,i)=>v-b[i]);
const mul=(a,t)=>a.map(v=>v*t);
const dot=(a,b)=>a.reduce((v,x,i)=>v+x*b[i],0);
const mix=(a,b,u)=>a+(b-a)*u;
const clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
const choose=(zh,en)=>ui.lang?en:zh;
const rad=Math.PI/180;
let cam={...presets[0]};
let glide=null, pointerQuery=null, needsDraw=false, pinned=false, lastPose;
const contacts=new Map();
const scene=[];
let lidar, shader, base, lightPass, dots, depthTexture, fb, depthDirty=true;

async function inflate(id){
  const tag=$(id);
  const chars=atob(tag.textContent.trim());
  tag.remove();
  const arr=new Uint8Array(chars.length);
  for(let i=0;i<chars.length;i++)arr[i]=chars.charCodeAt(i);
  return new Response(new Blob([arr]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
}
function program(v,f) {
  const p=gl.createProgram(), uniforms={};
  for(const [type,src] of [[gl.VERTEX_SHADER,v],[gl.FRAGMENT_SHADER,f]]){
    const s=gl.createShader(type);
    gl.shaderSource(s,'#version 300 es\nprecision highp float;\n'+src);
    gl.compileShader(s);
    if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw new Error(gl.getShaderInfoLog(s));
    gl.attachShader(p,s);
    gl.deleteShader(s);
  }
  gl.linkProgram(p);
  if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw new Error(gl.getProgramInfoLog(p));
  const num=gl.getProgramParameter(p,gl.ACTIVE_UNIFORMS);
  for(let i=0;i<num;i++){
    const name=gl.getActiveUniform(p,i).name;
    uniforms[name]=gl.getUniformLocation(p,name);
  }
  return {p,u:uniforms};
}
function buffer(kind,data){
  const b=gl.createBuffer();
  gl.bindBuffer(kind,b);
  gl.bufferData(kind,data,gl.STATIC_DRAW);
  return b;
}
function layout(index,n,type,norm=false,stride=0,offset=0){
  gl.enableVertexAttribArray(index);
  gl.vertexAttribPointer(index,n,type,norm,stride,offset);
}
function readGLB(raw){
  const view=new DataView(raw);
  if(view.getUint32(0,true)!==0x46546c67||view.getUint32(8,true)!==raw.byteLength)throw new Error('Invalid glTF');
  const len=view.getUint32(12,true);
  const meta=JSON.parse(new TextDecoder().decode(new Uint8Array(raw,20,len)));
  const slice=i=>{
    const a=meta.accessors[i], block=meta.bufferViews[a.bufferView];
    return new Uint8Array(raw,28+len+block.byteOffset,block.byteLength);
  };
  for(const node of meta.nodes){
    const prim=meta.meshes[node.mesh].primitives[0];
    const vao=gl.createVertexArray();
    gl.bindVertexArray(vao);
    ['POSITION','NORMAL','COLOR_0'].forEach((name,i)=>{
      buffer(gl.ARRAY_BUFFER,slice(prim.attributes[name]));
      layout(i,i===2?4:3,i===2?gl.UNSIGNED_BYTE:gl.FLOAT,i===2);
    });
    buffer(gl.ELEMENT_ARRAY_BUFFER,slice(prim.indices));
    const name=node.extras.group;
    const id=({roof:1,terrain:2,pond:3,baseplate:4,columns:5,sheathing:5,framing:5,seats:5,benches:5,rail:5})[name]||0;
    scene.push({vao,count:meta.accessors[prim.indices].count,name,id});
    gl.bindVertexArray(null);
  }
}
function readCloud(bytes){
  if(bytes.byteLength!==183584*16)throw new Error('Wrong survey crop');
  const vao=gl.createVertexArray();
  gl.bindVertexArray(vao);
  buffer(gl.ARRAY_BUFFER,bytes);
  layout(0,3,gl.FLOAT,false,16,0);
  layout(1,4,gl.UNSIGNED_BYTE,false,16,12);
  gl.bindVertexArray(null);
  lidar={vao,count:bytes.byteLength/16};
}
const eyes=`
uniform vec3 uEye,uRight,uUp,uDir;
uniform vec4 uLens;
vec4 project(vec3 p){
  vec3 q=p-uEye;
  float z=dot(q,uDir);
  return vec4(dot(q,uRight)*uLens.x,
              dot(q,uUp)*uLens.y+z*uLens.z,
              1.00021*z-.06001,z);
}
`;
const light=`
vec3 sun=normalize(vec3(0.47,.92,-.39));
vec3 sunCoord(vec3 p){
  vec3 right=normalize(cross(sun,vec3(0,1,0)));
  vec3 up=cross(right,sun);
  vec3 q=p-vec3(2,2,-7);
  return vec3(dot(q,right)/33.,dot(q,up)/33.,-dot(q,sun)/70.);
}
`;
function makeShaders(){
  base=program(`
  out vec2 screen;
  void main(){
    screen=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
    gl_Position=vec4(screen,0.,1.);
  }`,`
  in vec2 screen;
  out vec4 color;
  void main(){
    float k=1.-smoothstep(.02,1.3,length(screen*vec2(.78,.97)-vec2(-.19,.18)));
    color=vec4(mix(vec3(.024,.080,.102),vec3(.114,.207,.207),k),1.);
  }`);
  lightPass=program(light+`
  layout(location=0) in vec3 position;
  void main(){gl_Position=vec4(sunCoord(position),1.);}`,`void main(){}`);
  shader=program(eyes+light+`
  layout(location=0) in vec3 position;
  layout(location=1) in vec3 normal;
  layout(location=2) in vec4 pigment;
  out vec3 pos,nn,albedo,shadow;
  void main(){
    pos=position;
    shadow=.5+.5*sunCoord(position);
    nn=normal; albedo=pigment.rgb;
    gl_Position=project(position);
  }`,light+`
  uniform vec3 uEye,uFocus;
  uniform int uPart;
  uniform highp sampler2DShadow uSun;
  uniform float uScale,uInk;
  in vec3 pos,nn,albedo,shadow;
  out vec4 color;
  float visibility(float bias){
    if(abs(shadow.x-.5)>.498||abs(shadow.y-.5)>.498)return 1.;
    float v=0.;
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)
      v+=texture(uSun,shadow+vec3(float(x)/2048.,float(y)/2048.,-bias));
    return v/9.;
  }
  float line(float x,float wt) {
    float d=abs(fract(x-.5)-.5);
    float w=fwidth(x);
    return (1.-smoothstep(0.,max(.0001,wt*w),d))*(1.-smoothstep(.3,1.,w));
  }
  void main(){
    vec3 V=normalize(uEye-pos);
    vec3 N=normalize(nn);
    if(dot(N,V)<0.)N=-N;
    float slope=max(.0,dot(N,sun));
    float k=visibility(.000069+.000155*(1.-slope));
    float direct=k*slope;
    float sky=.48+.52*max(-.42,N.y);
    vec3 base=albedo;
    vec3 diffuse=sky*vec3(.58,.78,.90)+vec3(.097,.136,.12)
      +vec3(1.03,.91,.70)*direct + vec3(.29,.36,.32)*max(0.,dot(N,normalize(vec3(-.74,.23,.73))));
    if(uPart==5){
      float t=length(pos.xz*vec2(.92,1.2))+.003*sin(pos.y*39.);
      float grain=sin(t*519.+3.*sin(154.*t))*sin(t*874.);
      base*=1.+.11*grain*(1.-smoothstep(.001,.004,fwidth(t)));
    }
    float spec=pow(max(.0,dot(N,normalize(V+sun))),uPart==1?51.:12.);
    vec3 rgb=base*diffuse+vec3(.98,.97,.85)*spec*k*(uPart==1?.27:.037);
    float rim=pow(1.-max(0.,dot(N,V)),4.);
    rgb+=rim*vec3(.063,.119,.115)*sky;
    float r=length(pos.xz-uFocus.xz);
    if(uPart==2){
      float contours=.09*line(pos.y*4.,1.25)+.15*line(pos.y,1.1);
      float grid=.035*max(line(pos.x,1.),line(pos.z,1.));
      rgb*=.78;
      rgb+=vec3(.39,.61,.39)*(contours+grid);
    }
    if(uPart==3){
      rgb+=vec3(.047,.117,.135)*(.32+rim);
      rgb+=.009*vec3(.6,.8,.83)*line(pos.z*2.,1.5);
    }
    float recede=smoothstep(max(3.0,.34*uScale),max(8.,.93*uScale),r);
    float strength=1.-smoothstep(10.,60.,uScale);
    rgb=mix(rgb,rgb*vec3(.145,.229,.25)+vec3(.009,.023,.024),recede*strength*.96);
    float ink=smoothstep(9.,49.,uScale)*uInk;
    if(uPart==4)rgb*=.68;
    if(uPart==2||uPart==3||uPart==4)rgb*=mix(vec3(1.),vec3(.13,.236,.275),ink);
    rgb+=vec3(.001,.004,.006)*ink;
    rgb=mix(rgb,vec3(.026,.073,.071),.17*smoothstep(12.,55.,length(uEye-pos)));
    rgb=pow(max(vec3(.0),rgb/(.87+rgb*.57)),vec3(1./2.2));
    color=vec4(rgb,1.);
  }`);
  dots=program(eyes+`
  layout(location=0) in vec3 position;
  layout(location=1) in vec4 sampleData;
  uniform vec3 uTarget;
  uniform float uSpan,uSize,uClip,uRoof,uOverlay,uShowFit;
  out vec3 pigment;
  out float weight,tag;
  void main(){
    float kind=sampleData.w;
    tag=uShowFit>0.&&kind>0.?kind:0.;
    gl_Position=project(position);
    gl_PointSize=1.;
    weight=0.;pigment=vec3(.0);
    if(position.y>uClip||(kind>0.&&uRoof<.5)){
      gl_Position=vec4(2.,2.,2.,1.);
      return;
    }
    float r=length((position-uTarget).xz);
    float k=smoothstep(6.,57.,uSpan);
    float distanceWeight=1.-smoothstep(uSpan*.56,uSpan*1.37,r);
    float z=max(.07,gl_Position.w);
    float size=mix(2.8,1.84,k)*clamp(sqrt(uSpan/z),.64,1.33);
    vec3 recorded=sampleData.rgb/255.;
    float b=dot(recorded,vec3(.20,.72,.08));
    float density=smoothstep(.23,12.,position.y);
    vec3 tint=mix(vec3(.44,.78,.69),vec3(.79,1.,.61),density);
    pigment=mix(recorded*1.61,tint*(.3+1.12*b),.67);
    weight=mix(.94,.64+.21*k,uOverlay)*(.22+.78*distanceWeight);
    if(uOverlay>.5&&uShowFit>.5&&r<3.17)weight*=.17;
    if(uOverlay>.5&&uShowFit<.5&&uSpan<15.)pigment*=vec3(1.12,1.68,1.39);
    if(tag>.5){
      gl_Position.z-=.011*uSize;
      size=clamp(6.9*sqrt(6./uSpan),4.,11.);
      pigment=tag<1.5?vec3(.69,1.,.78):vec3(1.,.57,.24);
      weight=.98;
    } else {
      gl_Position.z-=.000034;
      size*=mix(1.25,1.08,uOverlay);
    }
    gl_PointSize=clamp(uSize*size,1.,21.);
  }`,`
  in vec3 pigment;
  in float weight,tag;
  out vec4 color;
  void main(){
    vec2 p=gl_PointCoord-.5;
    float edge=length(p);
    if(edge>.5||weight<.012)discard;
    float alpha=weight*(1.-smoothstep(.35,.50,edge));
    vec3 rgb=pigment;
    if(tag>.5){
      rgb=mix(pigment,vec3(.025,.16,.133),smoothstep(.229,.397,edge));
      alpha=weight*(1.-smoothstep(.399,.5,edge));
    }
    color=vec4(rgb,alpha);
  }`);
}
function makeDepthMap(){
  depthTexture=gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D,depthTexture);
  gl.texImage2D(gl.TEXTURE_2D,0,gl.DEPTH_COMPONENT24,2048,2048,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
  for(const p of [gl.TEXTURE_MIN_FILTER,gl.TEXTURE_MAG_FILTER])gl.texParameteri(gl.TEXTURE_2D,p,gl.LINEAR);
  for(const p of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,p,gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_COMPARE_FUNC,gl.LEQUAL);
  fb=gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER,fb);
  gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,depthTexture,0);
  gl.drawBuffers([gl.NONE]);
  gl.readBuffer(gl.NONE);
  if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw new Error('Depth map unavailable');
  gl.bindFramebuffer(gl.FRAMEBUFFER,null);
}
function opaque(prog){
  for(const item of scene){
    if((item.id===1||item.name==="sheathing")&&!ui.roof)continue;
    if(prog===shader)gl.uniform1i(prog.u.uPart,item.id);
    gl.bindVertexArray(item.vao);
    gl.drawElements(gl.TRIANGLES,item.count,gl.UNSIGNED_INT,0);
  }
  gl.bindVertexArray(null);
}
function relight(){
  gl.bindTexture(gl.TEXTURE_2D,null);
  gl.bindFramebuffer(gl.FRAMEBUFFER,fb);
  gl.viewport(0,0,2048,2048);
  gl.enable(gl.DEPTH_TEST);
  gl.clear(gl.DEPTH_BUFFER_BIT);
  gl.useProgram(lightPass.p);
  gl.enable(gl.POLYGON_OFFSET_FILL);
  gl.polygonOffset(1.,2.);
  opaque(lightPass);
  gl.disable(gl.POLYGON_OFFSET_FILL);
  gl.bindFramebuffer(gl.FRAMEBUFFER,null);
  depthDirty=false;
}
function basis(){
  const w=canvas.clientWidth,h=canvas.clientHeight;
  const a=w/h;
  const s=cam.span*Math.max(1,(ui.preset===3?1.11:1.24)/a);
  const dy=Math.sin(cam.yaw),dx=Math.cos(cam.yaw);
  const e=Math.sin(cam.pitch),c=Math.cos(cam.pitch);
  const offset=[dy*c,e,dx*c], dir=mul(offset,-1);
  const up=[-dy*e,c,-dx*e],right=[dx,0,-dy];
  const k=1/Math.tan(18.7*rad);
  const distance=s*k*.5;
  const eye=add(cam.target,mul(offset,distance));
  return {w,h,s,right,up,dir,eye,lens:[k/a,k,(w<=740&&h>580)?-.044:.006,0]};
}
function use(prog,b){
  const u=prog.u;
  gl.useProgram(prog.p);
  gl.uniform3fv(u.uEye,b.eye);
  gl.uniform3fv(u.uDir,b.dir);
  gl.uniform3fv(u.uUp,b.up);
  gl.uniform3fv(u.uRight,b.right);
  gl.uniform4fv(u.uLens,b.lens);
  return u;
}
function ruler(b){
  const m=b.s/b.h*Math.min(126,b.w*.19);
  const mag=Math.pow(10,Math.floor(Math.log10(m)));
  const unit=[5,2,1].find(u=>mag*u<=m)*mag;
  const label=unit<1?Math.round(unit*100)+' cm':unit+' m';
  const indicator=$('ruler');
  indicator.querySelector('span').textContent=label;
  indicator.style.width=Math.round(unit*b.h/b.s)+'px';
  $('needle').setAttribute('transform','rotate('+(cam.yaw/rad)+' 35 35)');
}
function query(e){
  const b=lastPose,tip=$('tip');
  let hit,best=e.pointerType==='touch'?16:10;
  if(ui.preset===0&&ui.layer!==2&&ui.roof){
    for(const p of probes){
      const q=sub(p.slice(0,3),b.eye);
      const z=dot(q,b.dir);
      if(z<=.03)continue;
      const x=.5*b.w*(1+b.lens[0]*dot(q,b.right)/z);
      const y=.5*b.h*(1-b.lens[2]-b.lens[1]*dot(q,b.up)/z);
      const d=Math.hypot(x-e.clientX,y-e.clientY);
      if(d<best){hit=[p,x,y];best=d;}
    }
  }
  tip.hidden=!hit;
  canvas.style.cursor=hit?'crosshair':'';
  if(hit){
    const [p,x,y]=hit;
    const delta=p[3];
    tip.textContent=' ΔH  '+(delta>0?'+':'')+(delta*100).toFixed(2)+' cm\n  H   '+(28.615+p[1]).toFixed(3)+' m';
    tip.style.color=Math.abs(delta)<.1?'#bdffd3':'#ffc389';
    tip.style.left=clamp(x+16,5,b.w-tip.offsetWidth-5)+'px';
    tip.style.top=clamp(y-tip.offsetHeight-7,5,b.h-tip.offsetHeight-5)+'px';
  }
  return Boolean(hit);
}
function draw(t){
  needsDraw=false;
  if(!lidar)return;
  if(glide){
    const u=clamp((t-glide.start)/glide.ms,0,1);
    const step=u*u*(3.-2.*u);
    const a=glide.from,b=glide.to;
    cam={target:add(a.target,mul(sub(b.target,a.target),step)),
         yaw:mix(a.yaw,b.yaw,step),pitch:mix(a.pitch,b.pitch,step),
         span:Math.exp(mix(Math.log(a.span),Math.log(b.span),step))};
    if(u>=1)glide=null;
    else request();
  }
  const b=basis();
  lastPose=b;
  const pixelRatio=Math.min(devicePixelRatio||1,2,3000/Math.max(b.w,b.h));
  const W=Math.round(b.w*pixelRatio),H=Math.round(b.h*pixelRatio);
  if(canvas.width!==W||canvas.height!==H){
    canvas.width=W; canvas.height=H;
  }
  if(depthDirty&&ui.layer!==1)relight();
  gl.viewport(0,0,W,H);
  gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  gl.disable(gl.DEPTH_TEST);
  gl.useProgram(base.p);
  gl.drawArrays(gl.TRIANGLES,0,3);
  gl.enable(gl.DEPTH_TEST);
  if(ui.layer!==1){
    const u=use(shader,b);
    gl.uniform3fv(u.uFocus,cam.target);
    gl.uniform1f(u.uScale,cam.span);
    gl.uniform1f(u.uInk,ui.layer===0?1:0);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D,depthTexture);
    gl.uniform1i(u.uSun,0);
    opaque(shader);
  }
  if(ui.layer!==2){
    const u=use(dots,b);
    gl.uniform3fv(u.uTarget,cam.target);
    gl.uniform1f(u.uSpan,cam.span);
    gl.uniform1f(u.uSize,pixelRatio*clamp(Math.sqrt(b.w/1250),.66,1.16));
    gl.uniform1f(u.uRoof,ui.roof?1:0);
    gl.uniform1f(u.uOverlay,ui.layer===0?1:0);
    gl.uniform1f(u.uShowFit,ui.preset===0?1:0);
    gl.uniform1f(u.uClip,ui.clip?[4.33,3.25,3.19,4.4][ui.preset]:100);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
    gl.bindVertexArray(lidar.vao);
    gl.drawArrays(gl.POINTS,0,lidar.count);
    gl.bindVertexArray(null);
    gl.disable(gl.BLEND);
  }
  ruler(b);
  if(pointerQuery&&!pinned&&!glide)query(pointerQuery);
  pointerQuery=null;
}
function request(){
  if(!needsDraw){needsDraw=true;requestAnimationFrame(draw);}
}
function clearTip(){
  pinned=false;pointerQuery=null;
  canvas.style.cursor='';
  $('tip').hidden=true;
}
function annotate(){
  for(const e of all('[data-zh]'))e.textContent=ui.lang?e.dataset.en:e.dataset.zh;
  document.documentElement.lang=ui.lang?'en':'zh-Hans';
  $('lang').textContent=choose('EN','中文');
  for(const e of all('#about section'))e.hidden=e.lang!==document.documentElement.lang;
  const info=titles[ui.preset];
  $('label').textContent='0'+(ui.preset+1)+'　/　'+info[0];
  $('place').textContent=info[1+ui.lang];
  const el=$('elements');
  el.replaceChildren();
  function line(text,accent){
    const out=document.createElement('span');
    if(accent){
      const icon=document.createElement('i');
      icon.style.background=accent;
      out.appendChild(icon);
    }
    out.append(document.createTextNode(text));
    el.appendChild(out);
  }
  if(ui.preset===0&&ui.roof&&ui.layer!==2){
    line(choose('411 点　高差 < 10 cm','411 points　|ΔH| < 10 cm'),'#b7ffd2');
    line(choose('45 点　高差 ≥ 10 cm','45 points　|ΔH| ≥ 10 cm'),'#ff9c4c');
    line(choose('绝对高差中位数　2.09 cm','Median |ΔH|　2.09 cm'));
  }else if(ui.preset===0||ui.preset===1){
    if(ui.layer===1){
      line(choose('林下回波稀疏','Sparse under-canopy returns'));
      line(choose('屋面下方为推定结构','Timberwork is inferred'));
    }else{
      line(choose('屋面边长　4.49 m','Roof span　4.49 m'));
      line(choose('柱距　2.41 m','Post centres　2.41 m'));
      line(choose('台基　32 × 32 块地砖','Plinth　32 × 32 tiles'));
    }
  }else if(ui.preset===2){
    line(choose('桥面　3.30 × 1.51 m','Deck　3.30 × 1.51 m'));
    line(choose('水面基准　28.615 m','Pond datum　28.615 m'));
  }else{
    line(choose('测区　59 × 59 m','Survey crop　59 × 59 m'));
    line(choose('点云总量　183,584','Total returns　183,584'));
    line('JGD2011　/　IX');
  }
  for(const e of all('button[data-id]'))e.setAttribute('aria-pressed',+e.dataset.id===ui.preset);
  for(const e of all('button[data-mode]'))e.setAttribute('aria-pressed',+e.dataset.mode===ui.layer);
  $('roof').setAttribute('aria-pressed',!ui.roof);
  $('clip').setAttribute('aria-pressed',ui.clip);
  $('clip').disabled=ui.layer===2;
  $('roof').disabled=ui.preset===2||ui.preset===3;
}
function refresh(){
  clearTip();annotate();request();
}
function move(id,init=false){
  const a=cam,b={...presets[id]};
  b.yaw+=Math.PI*2*Math.round((cam.yaw-b.yaw)/(Math.PI*2));
  if(init||matchMedia('(prefers-reduced-motion: reduce)').matches){
    cam=b;glide=null;
  }else{
    const far=Math.max(a.span/b.span,b.span/a.span);
    glide={from:a,to:b,start:performance.now(),ms:far>3?850:615};
  }
  ui.preset=id;
  ui.roof=id!==1;
  ui.clip=id!==3;
  depthDirty=true;
  refresh();
}
function orbit(dx,dy){
  cam.yaw-=.0067*dx;
  cam.pitch=clamp(cam.pitch+.0055*dy,-.26,1.561);
}
function pan(dx,dy){
  const b=basis(), m=b.s/b.h;
  cam.target=add(cam.target,add(mul(b.right,-dx*m),mul(b.up,dy*m)));
  cam.target[0]=clamp(cam.target[0],-35,30);
  cam.target[1]=clamp(cam.target[1],-1.,29.);
  cam.target[2]=clamp(cam.target[2],-46,19);
}
function zoom(scale){
  cam.span=clamp(cam.span*scale,.29,139);
}
function inputs(){
  canvas.addEventListener('contextmenu',e=>e.preventDefault());
  canvas.addEventListener('pointerdown',e=>{
    canvas.setPointerCapture(e.pointerId);
    clearTip();glide=null;
    canvas.classList.add('drag');
    contacts.set(e.pointerId,{x:e.clientX,y:e.clientY,firstX:e.clientX,firstY:e.clientY,pan:e.button!==0||e.shiftKey,tap:true});
  });
  canvas.addEventListener('pointermove',e=>{
    const a=contacts.get(e.pointerId);
    if(!a){
      if(!pinned&&lastPose&&!glide&&e.pointerType==='mouse')query(e);
      return;
    }
    const dx=e.clientX-a.x,dy=e.clientY-a.y;
    if(Math.hypot(e.clientX-a.firstX,e.clientY-a.firstY)>4)a.tap=false;
    if(contacts.size>1){
      const other=Array.from(contacts.values()).find(b=>b!==a);
      a.tap=other.tap=false;
      const old=Math.hypot(a.x-other.x,a.y-other.y);
      const len=Math.hypot(e.clientX-other.x,e.clientY-other.y);
      if(old>4&&len>4)zoom(old/len);
      pan(dx*.5,dy*.5);
    }else if(a.pan)pan(dx,dy);
    else orbit(dx,dy);
    a.x=e.clientX;a.y=e.clientY;
    request();
  });
  function end(e){
    const a=contacts.get(e.pointerId);
    contacts.delete(e.pointerId);
    if(!contacts.size)canvas.classList.remove('drag');
    if(a&&a.tap&&e.type==='pointerup'&&lastPose)pinned=query(e);
  }
  canvas.addEventListener('pointerup',end);
  canvas.addEventListener('pointercancel',end);
  canvas.addEventListener('lostpointercapture',end);
  canvas.addEventListener('pointerleave',()=>{if(!pinned)clearTip();});
  canvas.addEventListener('wheel',e=>{
    e.preventDefault();clearTip();glide=null;
    zoom(Math.exp(clamp(e.deltaY*(e.deltaMode===1?.027:.0014),-.34,.34)));
    request();
  },{passive:false});
  for(const b of all('[data-mode]'))b.onclick=()=>{ui.layer=+b.dataset.mode;refresh();};
  for(const b of all('[data-id]'))b.onclick=()=>move(+b.dataset.id);
  $('lang').onclick=()=>{ui.lang=1-ui.lang;refresh();};
  $('roof').onclick=()=>{ui.roof=!ui.roof;depthDirty=true;refresh();};
  $('clip').onclick=()=>{ui.clip=!ui.clip;refresh();};
  $('reset').onclick=()=>move(ui.preset);
  $('info').onclick=$('credits').onclick=()=>{$('about').showModal();};
  document.querySelector('.close').onclick=()=>$('about').close();
  $('about').onclick=e=>{if(e.target!==$('about'))return;
    const box=e.target.getBoundingClientRect();
    if(e.clientY<box.top||e.clientY>box.bottom||e.clientX<box.left||e.clientX>box.right)e.target.close();};
  window.addEventListener('keydown',e=>{
    if($('about').open||e.altKey||e.metaKey||e.ctrlKey)return;
    if(['1','2','3','4'].includes(e.key))move(+e.key-1);
    else if(e.key.toLowerCase()==='r')move(ui.preset);
    else if(e.key===' '&&!e.target.closest('button')){
      e.preventDefault();ui.layer=(ui.layer+1)%3;refresh();
    }else if(e.key==='Escape')clearTip();
    else if(e.key==='-'||e.key==='+'||e.key==='='){
      glide=null;zoom(e.key==='-'?1.18:1/1.18);refresh();
    }else if(e.key.startsWith('Arrow')){
      e.preventDefault();glide=null;
      orbit(e.key==='ArrowLeft'?-12:e.key==='ArrowRight'?12:0,
            e.key==='ArrowDown'?-12:e.key==='ArrowUp'?12:0);
      refresh();
    }
  });
  window.addEventListener('resize',()=>{clearTip();request();});
}
async function start(){
  if(!gl||!window.DecompressionStream)throw new Error('Requires WebGL 2 and DecompressionStream');
  makeShaders();makeDepthMap();
  const [building,points]=await Promise.all([inflate('building'),inflate('survey')]);
  readGLB(building);readCloud(points);
  if((navigator.language||'').startsWith('en'))ui.lang=1;
  inputs();move(0,true);
  draw(performance.now());
  busy.hidden=true;
  canvas.addEventListener('webglcontextlost',e=>{
    e.preventDefault();busy.hidden=false;busy.textContent='请重新载入此文件 / Please reload this file';
  });
}
start().catch(err=>{
  console.error(err);
  busy.hidden=false;
  busy.textContent='需要使用支持 WebGL 2 的新版浏览器。 Open in a recent WebGL 2 browser. '+err.message;
});

