import * as THREE from "./three.module.min.js";
import { makeYours } from "./yours.js";
import { makeYoursUI } from "./yoursui.js";

const canvas = document.getElementById('c');
let renderer;
try { renderer = new THREE.WebGLRenderer({canvas, antialias:false, powerPreference:'high-performance'}); }
catch(e){ document.getElementById('err').style.display='grid'; throw e; }
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;

const scene = new THREE.Scene();
scene.fog = new THREE.Fog(0x888899, 90, 190);
const camera = new THREE.PerspectiveCamera(19, 1, 1, 600);

// repeatable randomness
let seed = 7; const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
const R = (a,b) => a + rnd()*(b-a);
const hash = (x,y) => { const s = Math.sin(x*127.1 + y*311.7)*43758.5453; return s - Math.floor(s); };
const noise = (x,y) => { const i=Math.floor(x), j=Math.floor(y), f=x-i, g=y-j, u=f*f*(3-2*f), v=g*g*(3-2*g);
  return (hash(i,j)*(1-u)+hash(i+1,j)*u)*(1-v) + (hash(i,j+1)*(1-u)+hash(i+1,j+1)*u)*v; };
const fbm = (x,y) => noise(x,y)*.6 + noise(x*2.1,y*2.1)*.28 + noise(x*4.3,y*4.3)*.12;

// ---- the island's shape
const POND = {x:3.5, z:5.5, r:4.6}, RISE={x:-5,z:-5,h:1.5}; let SHAPE=4, root=new THREE.Group(); scene.add(root);
const rim = a => 15 + 2.6*(fbm(Math.cos(a)*1.9+SHAPE, Math.sin(a)*1.9+SHAPE)-.5)*2;
const pondDist = (x,z) => Math.hypot(x-POND.x, (z-POND.z)*1.15) + (fbm(x*.5,z*.5)-.5)*1.6;
const smooth = (a,b,x) => { const t=Math.min(1,Math.max(0,(x-a)/(b-a))); return t*t*(3-2*t); };
function ground(x,z){
  let h = (fbm(x*.14+9, z*.14+3)-.5)*1.7;
  h += RISE.h*Math.exp(-((x-RISE.x)**2+(z-RISE.z)**2)/34);             // the tower's rise
  const p = pondDist(x,z);
  h = h*smooth(POND.r-.4, POND.r+2, p) - 1.1*(1-smooth(POND.r-1.6, POND.r+.5, p));
  return h;
}

// ---- terrain: top and rocky underside
function ringMesh(rings, segs, fn, colorFn){
  const pos=[], col=[], idx=[];
  for(let i=0;i<=rings;i++) for(let j=0;j<=segs;j++){
    const a=j/segs*Math.PI*2, v=fn(i/rings,a); pos.push(v.x,v.y,v.z); const c=colorFn(v,i/rings); col.push(c.r,c.g,c.b);
  }
  for(let i=0;i<rings;i++) for(let j=0;j<segs;j++){ const k=i*(segs+1)+j; idx.push(k,k+1,k+segs+1, k+1,k+segs+2,k+segs+1); }
  const g=new THREE.BufferGeometry();
  g.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));
  g.setAttribute('color',new THREE.Float32BufferAttribute(col,3));
  g.setIndex(idx); g.computeVertexNormals(); return g;
}
const C = h => new THREE.Color(h);
const PATH = [[-4,-2.5],[-1,-.5],[.5,1.5],[1.8,3]];
const pathDist = (x,z) => { let d=99; for(let i=0;i<PATH.length-1;i++){ const [ax,az]=PATH[i],[bx,bz]=PATH[i+1], t=Math.max(0,Math.min(1,((x-ax)*(bx-ax)+(z-az)*(bz-az))/((bx-ax)**2+(bz-az)**2))); d=Math.min(d,Math.hypot(x-ax-(bx-ax)*t,z-az-(bz-az)*t)); } return d; };
// ---- grass
const uTime = {value:0};
function blades(n, c1=0x5d7434, c2=0xb3a455, skip=null){
  const g = new THREE.PlaneGeometry(.075, 1, 1, 3); g.translate(0,.5,0);
  const p = g.attributes.position; for(let i=0;i<p.count;i++){ const y=p.getY(i); p.setX(i, p.getX(i)*(1-y*.9)); p.setZ(i, y*y*.22); }
  g.computeVertexNormals();
  const nrm=g.attributes.normal; for(let i=0;i<nrm.count;i++) nrm.setXYZ(i,0,1,0);
  const m = new THREE.MeshStandardMaterial({color:0xffffff, roughness:1, side:THREE.DoubleSide});
  m.onBeforeCompile = s => { s.uniforms.uTime = uTime;
    s.vertexShader = 'uniform float uTime; varying float vH;\n' + s.vertexShader.replace('#include <begin_vertex>',
      `#include <begin_vertex>
       vH = position.y; vec3 at = instanceMatrix[3].xyz;
       float w = sin(uTime*1.6 + at.x*.45 + at.z*.3)*.14 + sin(uTime*3.7 + at.x*1.7)*.04;
       transformed.x += w*position.y*position.y; transformed.z += w*.5*position.y*position.y;`);
    s.fragmentShader = 'varying float vH;\n' + s.fragmentShader.replace('#include <color_fragment>', '#include <color_fragment>\n diffuseColor.rgb *= mix(.45, 1.35, vH);')
      .replace('#include <normal_fragment_begin>', '#include <normal_fragment_begin>\n normal = normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz);');
  };
  const mesh = new THREE.InstancedMesh(g, m, n); const d = new THREE.Object3D();
  let k=0;
  while(k<n){
    const a=R(0,6.283), r=Math.sqrt(rnd())*(rim(a)-.3), x=Math.cos(a)*r, z=Math.sin(a)*r;
    if(pondDist(x,z)<POND.r+.15 || (skip && skip(x,z))) continue;
    const onPath = pathDist(x,z)<1.1 || (!skip && (Math.hypot(x+1.5,z+4.2)<1.4 || Math.hypot(x+6.2,z+5.8)<2.6));
    if(onPath && rnd()<.95) continue;
    const clump = fbm(x*.6,z*.6);
    d.position.set(x, ground(x,z)-.03, z); d.rotation.set(R(-.25,.25), R(0,6.283), R(-.25,.25));
    d.scale.set(R(.8,1.4), R(.2,.45)+clump*clump*.75, 1); d.updateMatrix(); mesh.setMatrixAt(k, d.matrix);
    mesh.setColorAt(k, C(c1).lerp(C(c2), Math.max(0,Math.min(1,(fbm(x*.22+2,z*.22)-.35)*2.4))).multiplyScalar(R(.8,1.15)));
    k++;
  }
  mesh.receiveShadow = true; return mesh;
}

// ---- helpers for built things
const std = (color, extra={}) => new THREE.MeshStandardMaterial({color, roughness:.95, flatShading:true, ...extra});
function add(geo, mat, x,y,z, parent=root){ const m=new THREE.Mesh(geo,mat); m.position.set(x,y,z); m.castShadow=m.receiveShadow=true; parent.add(m); return m; }

const windowMat = new THREE.MeshBasicMaterial({color:0xffc56b});

// ---- flames, used by the fire and the torches
function dot(inner, outer){ const c=document.createElement('canvas'); c.width=c.height=64; const g=c.getContext('2d'), gr=g.createRadialGradient(32,32,1,32,32,31); gr.addColorStop(0,inner); gr.addColorStop(1,outer); g.fillStyle=gr; g.fillRect(0,0,64,64); const t=new THREE.CanvasTexture(c); t.colorSpace=THREE.SRGBColorSpace; return t; }
const flameTex = dot('rgba(255,235,170,1)','rgba(255,90,10,0)'), glowTex = dot('rgba(255,170,80,.55)','rgba(255,120,40,0)');
const sprite = (tex, blend=true) => new THREE.Sprite(new THREE.SpriteMaterial({map:tex, transparent:true, depthWrite:false, blending: blend?THREE.AdditiveBlending:THREE.NormalBlending}));
let fires=[];
function fire(x,y,z,size,power,range,shadow){
  const tongues=[]; for(let i=0;i<9;i++){ const s=sprite(flameTex); root.add(s); tongues.push({s,o:rnd(),dx:R(-.4,.4),dz:R(-.4,.4)}); }
  const glow=sprite(glowTex); glow.position.set(x,y+size*.5,z); root.add(glow);
  const light=new THREE.PointLight(0xff8a35, power, range, 1.6); light.position.set(x,y+size*.9,z); root.add(light);
  if(shadow){ light.castShadow=true; light.shadow.mapSize.set(512,512); light.shadow.bias=-.004; }
  fires.push({x,y,z,size,power,light,glow,tongues,ph:rnd()*9});
}
// embers
const embers=new THREE.Points(new THREE.BufferGeometry(), new THREE.PointsMaterial({color:0xffb04a,size:.09,transparent:true,blending:THREE.AdditiveBlending,depthWrite:false}));
embers.geometry.setAttribute('position', new THREE.Float32BufferAttribute(new Float32Array(60*3),3)); embers.frustumCulled=false; scene.add(embers);

const wood = [0x6a5138,0x574330,0x7a5f40].map(c=>std(c));

// ---- water
const waterMat = new THREE.ShaderMaterial({
  uniforms:{uTime, deep:{value:C(0x0f2a2e)}, sky:{value:C(0x8899bb)}},
  transparent:true,
  vertexShader:`varying vec3 w; varying vec2 l; void main(){ l=position.xy; vec4 p=modelMatrix*vec4(position,1.); w=p.xyz; gl_Position=projectionMatrix*viewMatrix*p; }`,
  fragmentShader:`uniform float uTime; uniform vec3 deep, sky; varying vec3 w; varying vec2 l;
    float h(vec2 p){ return fract(sin(dot(p,vec2(12.9,78.2)))*43758.5); }
    float n(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h(i),h(i+vec2(1,0)),f.x), mix(h(i+vec2(0,1)),h(i+1.),f.x), f.y); }
    float wave(vec2 p){ return n(p*1.3+vec2(uTime*.25,uTime*.11))*.6 + n(p*3.1-vec2(uTime*.3,-uTime*.2))*.4; }
    void main(){
      vec2 p=w.xz; float e=.08; vec3 N=normalize(vec3((wave(p-vec2(e,0))-wave(p+vec2(e,0)))*1.6, 1., (wave(p-vec2(0,e))-wave(p+vec2(0,e)))*1.6));
      vec3 V=normalize(cameraPosition-w); float fr=pow(1.-max(dot(N,V),0.),2.2);
      vec3 c=mix(deep, sky, .12+fr*.75) + sky*smoothstep(.93,1.,reflect(-V,N).y)*.25;
      gl_FragColor=vec4(c, .93*(1.-smoothstep(4.9,5.6,length(l))));
    }`});

function pine(x,z,s){ const y=ground(x,z); add(new THREE.CylinderGeometry(.14*s,.22*s,1.2*s,6), std(0x3f2b1c), x,y+.5*s,z);
  for(let i=0;i<5;i++){ const m=add(new THREE.ConeGeometry((1.35-i*.2)*s, 1.25*s, 9, 1), std(C(0x233d2a).lerp(C(0x4a6236), i/6)), x, y+(1.35+i*.58)*s, z); m.rotation.y=R(0,6); } }
[[-11,-2,1.25],[-10,1.5,.9],[-12,3,.7],[3,-10,1.3],[5.2,-9,.9],[1,-12,.8],[10,-5,1.1],[11,-2.5,.75],[-2,-11,1]].forEach(p=>pine(...p));
for(let i=0;i<50;i++){ const a=R(0,6.283), r=Math.sqrt(rnd())*(rim(a)-.6), x=Math.cos(a)*r, z=Math.sin(a)*r; if(pondDist(x,z)<POND.r-.4) continue; const m=add(new THREE.DodecahedronGeometry(R(.12,.55)*(rnd()<.1?2:1)), std(C(0x6f6a63).multiplyScalar(R(.7,1.1))), x, ground(x,z), z); m.scale.y=R(.5,.8); m.rotation.set(R(0,6),R(0,6),0); }

// ---- clouds and a few floating stones
const puff = (()=>{ const c=document.createElement('canvas'); c.width=c.height=256; const g=c.getContext('2d');
  for(let i=0;i<60;i++){ const x=128+R(-70,70), y=128+R(-28,28), r=R(18,52), gr=g.createRadialGradient(x,y,0,x,y,r); gr.addColorStop(0,'rgba(255,255,255,.22)'); gr.addColorStop(1,'rgba(255,255,255,0)'); g.fillStyle=gr; g.fillRect(0,0,256,256); }
  return new THREE.CanvasTexture(c); })();
const clouds=[];
for(let i=0;i<70;i++){ const s=sprite(puff,false); const a=R(0,6.283), r=R(14,62), y=R(-22,-7); const w=R(12,30); s.scale.set(w,w*.6,1); s.material.opacity=R(.55,.95); s.material.fog=false; scene.add(s); clouds.push({s,a,r,y,v:R(.004,.012)}); }
const floaters=[]; for(let i=0;i<9;i++){ const a=R(0,6.283), r=R(18,24); const m=add(new THREE.DodecahedronGeometry(R(.3,1.1)), std(0x55483c), Math.cos(a)*r, R(-7,1), Math.sin(a)*r); floaters.push({m,y:m.position.y,ph:R(0,6)}); }

// ---- fireflies, stars, birds
function points(n, place, size, color){ const g=new THREE.BufferGeometry(), p=new Float32Array(n*3); for(let i=0;i<n;i++) p.set(place(), i*3); g.setAttribute('position', new THREE.BufferAttribute(p,3)); const m=new THREE.Points(g, new THREE.PointsMaterial({map:dot('#fff','rgba(255,255,255,0)'), color, size, transparent:true, depthWrite:false, blending:THREE.AdditiveBlending, fog:false})); m.frustumCulled=false; scene.add(m); return m; }
const flyHome=[]; const flies=points(70, ()=>{ const x=R(-10,10), z=R(-6,11), v=[x, ground(x,z)+R(.6,2.2), z]; flyHome.push([...v,R(0,9)]); return v; }, .28, 0xd8ff8a);
const stars=points(500, ()=>{ const a=R(0,6.283), e=R(-.1,1.2), r=260; return [Math.cos(a)*Math.cos(e)*r, Math.sin(e)*r, Math.sin(a)*Math.cos(e)*r]; }, 1.6, 0xdfe6ff);
const birds=[]; for(let i=0;i<5;i++){ const g=new THREE.Group(); for(const s of [-1,1]){ const w=new THREE.Mesh(new THREE.PlaneGeometry(.55,.14), new THREE.MeshBasicMaterial({color:0x1d1b22, side:THREE.DoubleSide})); w.geometry.translate(s*.27,0,0); w.rotation.x=-Math.PI/2; g.add(w);} scene.add(g); birds.push({g,o:i*.55, r:8+i*.6}); }

// ======== three islands: a city wall, a forest with a waterfall, ruins in the mountains
const ISLES=[
 { name:'City wall', pond:{x:7,z:4.5,r:3}, path:[[0,-4],[0,0],[-1,5],[-2,12]], rise:{x:0,z:-10,h:1.6}, shape:4, tint:0xffffff, grade:[1,1,1], bird:0x1d1b22, flies:false,
   views:[['Gate',{t:[0,2.6,-4.5],d:52,el:.22,az:.12}],['Market',{t:[-2,.6,2],d:40,el:.45,az:-.3}]] },
 { name:'Forest falls', pond:{x:-6.6,z:-.6,r:4.2}, path:[[9,9],[4,4],[2,0],[3,-6]], rise:{x:6,z:-8,h:1.6}, shape:11, tint:0xe4f6e8, grade:[.97,1.03,.98], bird:0x22261c, flies:true,
   views:[['Falls',{t:[-8,3,-1],d:46,el:.24,az:.75}],['Camp',{t:[3,.6,-1],d:36,el:.46,az:-.2}]] },
 { name:'Mountain ruins', pond:{x:5.5,z:5,r:3.8}, path:[[-1,-4],[0,3],[-3,8],[-5,11]], rise:{x:-3,z:-5,h:1.6}, shape:23, tint:0xc4d8ff, grade:[.93,.99,1.09], bird:0x0f1018, flies:false,
   views:[['Ruins',{t:[-3,2.4,-4],d:46,el:.24,az:.1}],['Ice',{t:[4.5,.4,4],d:36,el:.5,az:-.2}]] },
 { name:'Your picture', pond:{x:0,z:40,r:.5}, path:[[0,11],[0,4]], rise:{x:0,z:-10,h:.9}, shape:7, tint:0xffffff, grade:[1,1,1], bird:0x1d1b22, flies:false,
   views:[['Front',{t:[0,1.6,-1],d:60,el:.34,az:0}],['Side',{t:[0,1.6,-1],d:64,el:.46,az:1.1}]] } ];
function use(i){ const T=ISLES[i]; Object.assign(POND,T.pond); PATH.length=0; PATH.push(...T.path); Object.assign(RISE,T.rise); SHAPE=T.shape; }
function land_(topCol, underA, underB){
  const t_=new THREE.Mesh(ringMesh(90,220,(t,a)=>{ const r=t*rim(a), x=Math.cos(a)*r, z=Math.sin(a)*r; return new THREE.Vector3(x, ground(x,z)-.55*smooth(.94,1,t), z); }, topCol),
    new THREE.MeshStandardMaterial({vertexColors:true,roughness:1,side:THREE.DoubleSide})); t_.receiveShadow=true; root.add(t_);
  root.add(new THREE.Mesh(ringMesh(40,220,(t,a)=>{ const base=rim(a), r=base*(1-Math.pow(t,1.5))*(1+(fbm(a*7,t*9)-.5)*.35*Math.sin(Math.PI*Math.min(1,t*1.6))), x=Math.cos(a)*r, z=Math.sin(a)*r;
    return new THREE.Vector3(x, t===0 ? ground(Math.cos(a)*base,Math.sin(a)*base)-.55 : -.6-t*13-fbm(a*5,t*6)*2.4*t, z); }, (v,t)=>C(underA).lerp(C(underB),Math.min(1,t*1.5))),
    new THREE.MeshStandardMaterial({vertexColors:true,roughness:1,flatShading:true,side:THREE.DoubleSide})));
  return t_; }
const clearing=(x,z,list)=>list.some(([a,b,r])=>Math.hypot(x-a,z-b)<r);
const onIsland=(x,z,edge=.8)=>Math.hypot(x,z)<rim(Math.atan2(z,x))-edge;
function scatterRocks(n,col){ for(let i=0;i<n;i++){ const a=R(0,6.283), r=Math.sqrt(rnd())*(rim(a)-.6), x=Math.cos(a)*r, z=Math.sin(a)*r; if(pondDist(x,z)<POND.r-.4) continue; const m=add(new THREE.DodecahedronGeometry(R(.1,.4)), std(C(col).multiplyScalar(R(.75,1.1))), x, ground(x,z), z); m.scale.y=R(.5,.8); m.rotation.set(R(0,6),R(0,6),0); } }
function waterDisc(){ const w=new THREE.Mesh(new THREE.CircleGeometry(5.7,80), waterMat); w.rotation.x=-Math.PI/2; const s=(POND.r+1.1)/5.7; w.scale.set(s,s,1); w.position.set(POND.x,-.3,POND.z); root.add(w); return w; }
function lamp(x,z,h=1.7){ const y=Math.max(ground(x,z),-.3); add(new THREE.CylinderGeometry(.06,.09,h,6), wood[1], x, y+h/2, z); add(new THREE.CylinderGeometry(.14,.08,.22,7), std(0x2a1c12), x, y+h+.05, z); fire(x,y+h+.1,z,.4,5,7,false); }
function campfire(fx,fz,size=1.1){ const fy=ground(fx,fz);
  for(let i=0;i<6;i++){ const a=i/6*6.283, l=add(new THREE.CylinderGeometry(.09,.13,1.2,6), std(0x4a2e1a), fx+Math.cos(a)*.3, fy+.42, fz+Math.sin(a)*.3); l.rotation.set(Math.sin(a)*.65,0,-Math.cos(a)*.65); }
  for(let i=0;i<11;i++){ const a=i/11*6.283; add(new THREE.DodecahedronGeometry(R(.16,.25)), std(0x6e6862), fx+Math.cos(a), fy+.1, fz+Math.sin(a)); }
  fire(fx,fy+.25,fz,size,24,15,true); }

// ---- masonry: courses of stones laid along a face, one instanced mesh per call
function courses(faces, colA, colB, moss=0){
  const stones=[];
  for(const [x,z,ry,len,y0,h] of faces){ const rows=Math.max(1,Math.round(h/.34)), rh=h/rows;
    for(let row=0;row<rows;row++){ let u=-len/2; let first=row%2; while(u<len/2-.02){ let w=Math.min(first?R(.2,.4):R(.45,.85), len/2-u); first=0; stones.push([x+Math.cos(ry)*(u+w/2), y0+rh*(row+.5), z-Math.sin(ry)*(u+w/2), ry, w-.04, rh-.035]); u+=w; } } }
  const im=new THREE.InstancedMesh(new THREE.BoxGeometry(1,1,1), std(0xffffff), stones.length), d=new THREE.Object3D();
  stones.forEach(([x,y,z,ry,w,h],i)=>{ d.position.set(x+Math.sin(ry)*R(-.04,.04), y, z+Math.cos(ry)*R(-.04,.04)); d.rotation.set(0,ry,0); d.scale.set(w,h,.2); d.updateMatrix(); im.setMatrixAt(i,d.matrix);
    im.setColorAt(i, C(colA).lerp(C(colB), rnd()).lerp(C(0x56603e), moss && y<1.2 && rnd()<moss ? .7 : 0)); });
  im.castShadow=im.receiveShadow=true; root.add(im); }
// a square block of masonry: a core and four faces
function keep(x,z,w,h,y0,colA,colB){ add(new THREE.BoxGeometry(w-.1,h,w-.1), std(0x3c3936), x,y0+h/2,z);
  courses([[x,z+w/2,0,w,y0,h],[x,z-w/2,Math.PI,w,y0,h],[x+w/2,z,Math.PI/2,w,y0,h],[x-w/2,z,-Math.PI/2,w,y0,h]], colA, colB, .3); }
function merlons(x0,z0,x1,z1,y){ const len=Math.hypot(x1-x0,z1-z0), n=Math.floor(len/.9); for(let i=0;i<=n;i++){ const t=i/Math.max(1,n); add(new THREE.BoxGeometry(.45,.5,.45), std(0x8a8076), x0+(x1-x0)*t, y+.25, z0+(z1-z0)*t).rotation.y=-Math.atan2(z1-z0,x1-x0); } }
function house(x,z,ry,w,d,h,roof,y){ const g=new THREE.Group(); g.position.set(x, y===undefined?ground(x,z)-.1:y, z); g.rotation.y=ry; root.add(g);
  add(new THREE.BoxGeometry(w,h,d), std([0xcdb89a,0xb9a184,0xd8c7a6,0xa88f76][(rnd()*4)|0]), 0,h/2,0,g);
  const s=new THREE.Shape(); s.moveTo(-w/2-.2,0); s.lineTo(w/2+.2,0); s.lineTo(0,w*.62); const geo=new THREE.ExtrudeGeometry(s,{depth:d+.3,bevelEnabled:false});
  add(geo, std(roof), 0,h,-(d+.3)/2,g);
  for(let yy=.8;yy<h-.3;yy+=1.1) for(const u of [-.28,.28]) if(rnd()<.8) add(new THREE.BoxGeometry(.28,.42,.06), windowMat, u*w, yy, d/2+.02, g);
  for(const u of [-.5,0,.5]) add(new THREE.BoxGeometry(.1,h,.08), std(0x4a3424), u*(w-.1), h/2, d/2+.01, g);
  add(new THREE.BoxGeometry(.3,.9,.3), std(0x55504a), w*.22, h+w*.45, -d*.2, g); return g; }

// ---- the fantasy of it: crystals, rune light, a dragon
const glowMat=(c,i=1.3)=>new THREE.MeshStandardMaterial({color:c,emissive:c,emissiveIntensity:i,flatShading:true,roughness:.3});
function crystals(x,z,color,n=6,h=1.6){ const m=glowMat(color,.9), y=ground(x,z); for(let i=0;i<n;i++){ const k=R(.35,1)*h, c=add(new THREE.ConeGeometry(k*.17,k,5), m, x+R(-.55,.55), y+k*.38, z+R(-.55,.55)); c.rotation.set(R(-.45,.45),R(0,6),R(-.45,.45)); }
  const g=sprite(dot('rgba(255,255,255,.55)','rgba(255,255,255,0)')); g.material.color.set(color); g.material.opacity=.5; g.position.set(x,y+h*.55,z); g.scale.setScalar(h*2.4); root.add(g); }
function wisps(n,color,place,size){ const list=Array.from({length:n},()=>{ const s=sprite(dot('rgba(255,255,255,1)','rgba(255,255,255,0)')); s.material.color.set(color); s.scale.setScalar(size); root.add(s); return {s,p:place(),o:R(0,6.28)}; });
  return t=>{ for(const w of list){ w.s.position.set(w.p[0]+Math.sin(t*.45+w.o)*.6, w.p[1]+Math.sin(t*.9+w.o*2)*.45, w.p[2]+Math.cos(t*.35+w.o)*.6); w.s.material.opacity=.55+.4*Math.sin(t*1.7+w.o*3); } }; }
function dragon(cx,cy,cz,rad,color){ const g=new THREE.Group(); root.add(g); const skin=std(color,{side:THREE.DoubleSide});
  const body=add(new THREE.ConeGeometry(.42,2.6,7), skin, 0,0,0, g); body.rotation.x=Math.PI/2; const tail=add(new THREE.ConeGeometry(.22,2.4,6), skin, 0,0,-2.2, g); tail.rotation.x=-Math.PI/2;
  add(new THREE.ConeGeometry(.2,1,6), skin, 0,.35,1.6, g).rotation.x=Math.PI/3; add(new THREE.ConeGeometry(.24,.6,5), skin, 0,.68,2.1, g).rotation.x=Math.PI/2;
  const wings=[-1,1].map(k=>{ const w=new THREE.Shape(); w.moveTo(0,.5); w.lineTo(k*3.4,.9); w.lineTo(k*2.5,-.2); w.lineTo(k*1.9,-.05); w.lineTo(k*1.2,-.8); w.lineTo(k*.7,-.45); w.lineTo(0,-.7);
    const holder=new THREE.Group(); g.add(holder); add(new THREE.ShapeGeometry(w), skin, 0,0,0, holder).rotation.x=Math.PI/2; return holder; });
  return t=>{ const a=t*.16; g.position.set(cx+Math.cos(a)*rad, cy+Math.sin(t*.7)*.6, cz+Math.sin(a)*rad*.55); g.rotation.set(0,Math.atan2(-Math.sin(a),Math.cos(a)*.55),Math.sin(a)*.15);
    const f=Math.sin(t*2.6)*.45; wings[0].rotation.z=-f; wings[1].rotation.z=f; }; }

// ---- the city wall
function buildCity(){
  const topMesh=land_(v=>{ const p=pondDist(v.x,v.z); const c=C(0x56652f).lerp(C(0x7d7c42),fbm(v.x*.35,v.z*.35));
      const paved=Math.max(1-smooth(5.5,8.5,Math.hypot(v.x*.8,v.z+.5)+(fbm(v.x,v.z)-.5)*3), 1-smooth(1,2,pathDist(v.x,v.z)), 1-smooth(-5,-3,v.z));
      c.lerp(C(0x8f8272).lerp(C(0x6f655a), hash(Math.floor(v.x*2.2),Math.floor(v.z*2.2))), paved); c.lerp(C(0x3b3428),1-smooth(POND.r-.2,POND.r+.5,p)); return c; }, 0x6b5844, 0x2e2a30);
  const g=blades(14000,0x5d7434,0xa8a052,(x,z)=>z<-3||Math.hypot(x*.8,z+.5)<8.5||pathDist(x,z)<1.6||pondDist(x,z)<POND.r+.8); root.add(g);
  const A=0x8d8378, B=0x5c554e, Z=-5, Y=-.2;
  // curtain walls, a walk on top, and a bend back at each end
  for(const [x0,z0,x1,z1] of [[-11.6,-4,-2.9,Z],[2.9,Z,11.6,-4],[-13,-7,-11.6,-4],[11.6,-4,13,-7]]){
    const len=Math.hypot(x1-x0,z1-z0), ry=-Math.atan2(z1-z0,x1-x0), mx=(x0+x1)/2, mz=(z0+z1)/2, nx=Math.sin(ry)*.45, nz=Math.cos(ry)*.45;
    add(new THREE.BoxGeometry(len,3.4,.8), std(0x3c3936), mx,Y+1.7,mz).rotation.y=ry;
    courses([[mx+nx,mz+nz,ry,len,Y,3.4],[mx-nx,mz-nz,ry+Math.PI,len,Y,3.4]], A, B, .35);
    add(new THREE.BoxGeometry(len,.2,1.15), std(0x70675d), mx,Y+3.45,mz).rotation.y=ry;
    merlons(x0+nx,z0+nz,x1+nx,z1+nz,Y+3.5); }
  for(const [x,z] of [[-11.6,-4],[11.6,-4]]){ keep(x,z,2.4,5,Y,A,B); add(new THREE.ConeGeometry(2,2.2,4), std(0x6b3a2e), x,Y+6.1,z).rotation.y=Math.PI/4; }
  // the gatehouse: two towers, an arch over the road, the doors standing open
  for(const x of [-2.6,2.6]){ keep(x,Z,2.5,6.2,Y,A,B); add(new THREE.ConeGeometry(2.1,2.6,4), std(0x6b3a2e), x,Y+7.5,Z).rotation.y=Math.PI/4;
    for(const yy of [3.3,4.8]) add(new THREE.BoxGeometry(.26,.55,.08), windowMat, x,Y+yy,Z+1.37);
    add(new THREE.BoxGeometry(.8,2,.06), std(x<0?0x8c2f28:0x2f4a6c), x,Y+2.4,Z+1.4); }
  add(new THREE.BoxGeometry(2.8,1.4,1.5), std(0x6f675d), 0,Y+4,Z); courses([[0,Z+.77,0,2.8,Y+3.3,1.4]], A, B); merlons(-1.2,Z+.7,1.2,Z+.7,Y+4.7);
  { const arch=add(new THREE.TorusGeometry(1.25,.24,6,20,Math.PI), std(0xa29789), 0,Y+2.1,Z+.8); arch.castShadow=true; }
  for(const s of [-1,1]){ const door=add(new THREE.BoxGeometry(.14,2.7,1.25), std(0x4a3020), s*1.2,Y+1.35,Z+1.35); door.rotation.y=s*.25; }
  for(const x of [-1.7,1.7]) lamp(x,-3.2,1.9);
  // banners on the wall, rune light over the gate
  const flags=[]; for(const [x,z,c] of [[-9,-4.2,0x8c2f6a],[-6,-4.5,0x2f4a8c],[6,-4.5,0x2f4a8c],[9,-4.2,0x8c2f6a]]){ const f=add(new THREE.PlaneGeometry(.8,1.9,4,6), std(c,{side:THREE.DoubleSide}), x,Y+2.2,z+.66); flags.push({f,base:f.geometry.attributes.position.array.slice(),o:x});
    add(new THREE.OctahedronGeometry(.18), glowMat(0xffd27a,.8), x,Y+2.5,z+.72); }
  add(new THREE.OctahedronGeometry(.34), glowMat(0x7fd8ff), 0,Y+4.05,Z+.82);
  // the wizard's spire, its crystal and rings floating over it
  const spire={x:-7.8,z:-9.2}; { const y=ground(spire.x,spire.z)-.2; add(new THREE.CylinderGeometry(.75,1.15,8.4,10), std(0x7d7488), spire.x,y+4.2,spire.z); add(new THREE.CylinderGeometry(1.25,.8,.8,10), std(0x8d8398), spire.x,y+8.6,spire.z);
    for(const [a,h] of [[.2,3],[1.1,5],[.5,6.6],[-.6,4]]) add(new THREE.BoxGeometry(.24,.6,.12), glowMat(0x9fe0ff,1), spire.x+Math.sin(a)*(1.12-h*.045), y+h, spire.z+Math.cos(a)*(1.12-h*.045)).rotation.y=a;
    spire.y=y+10.6; }
  const gem=add(new THREE.OctahedronGeometry(.75), glowMat(0x9a7bff,1.4), spire.x,spire.y,spire.z); gem.scale.y=1.6;
  const rings=[1.35,1.75].map(r=>add(new THREE.TorusGeometry(r,.05,6,40), glowMat(0xc8b0ff,1), spire.x,spire.y,spire.z));
  { const glow=sprite(dot('rgba(190,160,255,.6)','rgba(120,80,255,0)')); glow.position.set(spire.x,spire.y,spire.z); glow.scale.setScalar(7); root.add(glow); }
  crystals(-12,6,0x7fd8ff,5,1.2);
  const fly=dragon(1,12.6,-5,11.5,0x7a2a26);
  // the city behind it
  const roofs=[0x8c3f30,0x6b3a2e,0x3d5560,0x7a5a34,0x9a5236];
  for(const [x,z] of [[-9.5,-7],[-6.8,-7.6],[-4,-7.2],[-1,-8.4],[2,-7.4],[4.6,-7.8],[9.6,-7],[-7.6,-10],[-4.6,-10.4],[-2,-11.6],[1.2,-11],[3.8,-10.6],[8.4,-9.8],[-10,-9],[0,-13]]) if(onIsland(x,z,1)) house(x,z,R(-.25,.25),R(1.7,2.4),R(1.6,2.2),R(2.4,4.2),roofs[(rnd()*5)|0]);
  { const x=7, z=-9, y=ground(x,z)-.2; keep(x,z,1.9,7.6,y,0x9b9184,0x6b645c); add(new THREE.ConeGeometry(1.55,3.6,4), std(0x3d5560), x,y+9.4,z).rotation.y=Math.PI/4;
    add(new THREE.BoxGeometry(.6,1,.08), windowMat, x,y+6.4,z+1.07); add(new THREE.SphereGeometry(.16,8,6), std(0xd8b34a), x,y+11.35,z); }
  // the market outside the gate
  for(const [x,z,ry,cloth] of [[-5,.5,.4,0xa8382c],[-7.4,3,-.2,0x2f5a7a],[-4.4,4.2,1.1,0xc09030],[4.6,-1.2,-.5,0x4a6a3a]]){ const s=new THREE.Group(); s.position.set(x,ground(x,z),z); s.rotation.y=ry; root.add(s);
    add(new THREE.BoxGeometry(1.8,.7,.9), wood[0], 0,.35,0,s); for(const u of [-.85,.85]) for(const w of [-.45,.45]) add(new THREE.CylinderGeometry(.05,.05,1.9,5), wood[1], u,.95,w,s);
    for(let i=0;i<6;i++) add(new THREE.BoxGeometry(.34,.06,1.3), std(i%2?cloth:0xe8ddc4), -.85+i*.34,1.95,0,s).rotation.x=.18;
    for(let i=0;i<9;i++) add(new THREE.IcosahedronGeometry(.11,0), std([0xc8502c,0xd8a838,0x6f8a3a][i%3]), R(-.7,.7),.8,R(-.3,.3),s); }
  for(let i=0;i<14;i++){ const x=R(-4.5,-2.5), z=R(-2.6,-1), y=ground(x,z); if(i%2) add(new THREE.BoxGeometry(.55,.55,.55), wood[i%3], x,y+.27,z).rotation.y=R(0,3); else add(new THREE.CylinderGeometry(.26,.26,.68,10), std(0x7a5230), x,y+.34,z); }
  // the fountain
  const water=waterDisc();
  add(new THREE.TorusGeometry(POND.r+.15,.28,6,28), std(0x8d857a), POND.x,-.15,POND.z).rotation.x=Math.PI/2;
  add(new THREE.CylinderGeometry(.35,.5,1.6,8), std(0x9b9184), POND.x,.2,POND.z); add(new THREE.CylinderGeometry(.9,.35,.35,10), std(0x9b9184), POND.x,1.1,POND.z); add(new THREE.SphereGeometry(.25,8,6), std(0xb8ae9e), POND.x,1.55,POND.z);
  campfire(4,1.8,.8);
  for(const [x,z] of [[-10,1.5],[-11,5],[10.5,0],[12,3.5],[-7,8],[10,8],[-9,-1.5]]) if(onIsland(x,z)) pine(x,z,R(.7,1));
  scatterRocks(30,0x7a7470);
  return { top:topMesh, water, grass:g, anim:t=>{ fly(t); gem.position.y=spire.y+Math.sin(t*1.1)*.25; gem.rotation.y=t*.7; rings[0].rotation.set(t*.5,t*.3,0); rings[1].rotation.set(1.2+t*.2,0,t*.4);
    for(const b of flags){ const p=b.f.geometry.attributes.position; for(let i=0;i<p.count;i++){ const y=b.base[i*3+1]; p.setZ(i, Math.sin(t*2+y*2.4+b.o)*.09*(1-(y+.95)/1.9)); } p.needsUpdate=true; } } };
}

// ---- the forest and its waterfall
function broadleaf(x,z,s){ const y=ground(x,z); add(new THREE.CylinderGeometry(.13*s,.24*s,2*s,6), std(0x4a3524), x,y+s,z);
  const col=[0x4f7a32,0x688c38,0x3f6830,0x87963c][(rnd()*4)|0];
  for(let i=0;i<5;i++){ const m=add(new THREE.IcosahedronGeometry(R(.65,1.05)*s,0), std(C(col).multiplyScalar(R(.85,1.15))), x+R(-.7,.7)*s, y+R(2,3.1)*s, z+R(-.7,.7)*s); m.rotation.set(R(0,6),R(0,6),0); } }
function buildForest(){
  const topMesh=land_(v=>{ const p=pondDist(v.x,v.z); const c=C(0x33502a).lerp(C(0x6c8038),fbm(v.x*.35,v.z*.35));
      c.lerp(C(0x7a6646),1-smooth(.5,1.4,pathDist(v.x,v.z)+fbm(v.x*2,v.z*2)-.5)); c.lerp(C(0x3b3428),1-smooth(POND.r-.2,POND.r+.9,p)); return c; }, 0x6b5844, 0x26302a);
  const g=blades(38000,0x47682c,0x9aa84c,(x,z)=>x<-10.3&&z<5&&z>-8); root.add(g);
  const water=waterDisc();
  // the cliff on the left, in ledges
  const rock=()=>std(C(0x6d685c).lerp(C(0x45463c),rnd()));
  for(let z=-8;z<=5;z+=1.25) for(let k=0;k<3;k++){ const x=-10.9-k*1.15, h=(k===0?6.2:7.4+k*.5)*(1-.45*smooth(2,6,z))*(1-.3*smooth(-6,-9,z))+R(-.5,.5);
    if(!onIsland(x,z,.3)) continue; const lip=Math.abs(z+.75)<1.4&&k===0?5.6:h;
    for(let y=-.4;y<lip;y+=1.15){ const m=add(new THREE.DodecahedronGeometry(1,0), rock(), x+R(-.25,.25)-y*.05, y+.5, z+R(-.25,.25)); m.scale.set(R(.85,1.15),R(.65,.9),R(.85,1.1)); m.rotation.set(R(-.3,.3),R(0,6),R(-.3,.3)); }
    add(new THREE.DodecahedronGeometry(.9,0), std(C(0x4f7030).multiplyScalar(R(.85,1.15))), x-y0(lip), lip+.1, z).scale.y=.4;
    if(k>0 && rnd()<.55){ const px=x+R(-.3,.3), s=R(.5,.8); add(new THREE.CylinderGeometry(.08*s,.14*s,1*s,5), std(0x3f2b1c), px,lip+.6,z); for(let i=0;i<4;i++) add(new THREE.ConeGeometry((1.2-i*.22)*s,1.1*s,8), std(C(0x22402a).lerp(C(0x456236),i/5)), px, lip+1.1+i*.55*s, z); } }
  // the fall: a ribbon of moving streaks, foam and spray where it lands
  const fallMat=new THREE.ShaderMaterial({uniforms:{uTime}, transparent:true, side:THREE.DoubleSide, depthWrite:false,
    vertexShader:`varying vec2 u; void main(){ u=uv; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.); }`,
    fragmentShader:`uniform float uTime; varying vec2 u; float h(vec2 p){ return fract(sin(dot(p,vec2(12.9,78.2)))*43758.5); }
      float n(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h(i),h(i+vec2(1,0)),f.x), mix(h(i+vec2(0,1)),h(i+1.),f.x), f.y); }
      void main(){ float s=n(vec2(u.x*14., u.y*3.+uTime*2.6))*.65+n(vec2(u.x*30., u.y*7.+uTime*4.2))*.35;
        vec3 c=mix(vec3(.28,.55,.66), vec3(.95,.99,1.), smoothstep(.35,.8,s)+u.y*u.y*0.+ (1.-u.y)*.25);
        gl_FragColor=vec4(c, (.62+.35*s)*smoothstep(0.,.14,u.x)*smoothstep(1.,.86,u.x)); }`});
  { const geo=new THREE.PlaneGeometry(1,1,6,18), p=geo.attributes.position;
    for(let i=0;i<p.count;i++){ const u=p.getX(i)+.5, v=.5-p.getY(i), w=2+v*1.1; p.setXYZ(i, -10.45+1.5*Math.pow(v,.6)+Math.sin(u*9)*.08, 6-v*6.3, -.75+(.5-u)*w); }
    const f=new THREE.Mesh(geo,fallMat); root.add(f); const lipW=add(new THREE.BoxGeometry(1.8,.12,2), waterMat, -11.3,6,-.75); lipW.castShadow=false; }
  const mist=[]; for(let i=0;i<26;i++){ const s=sprite(puff,false); s.material.opacity=.4; root.add(s); mist.push({s,o:rnd(),dx:R(-.4,1.4),dz:R(-1.7,1.7)}); }
  for(const [x,z,r] of [[-8.6,-2.6,.8],[-8.5,1.3,.7],[-6.2,-3.8,.6],[-4.2,2.2,.55],[-7,2.9,.45]]) add(new THREE.DodecahedronGeometry(r), rock(), x,-.3,z).scale.y=.6;
  for(let i=0;i<20;i++){ const a=R(0,6.283), r=R(1.5,3.8), x=POND.x+Math.cos(a)*r, z=POND.z+Math.sin(a)*r*.85; if(x<-8) continue; const m=add(new THREE.CircleGeometry(R(.16,.34),10,.4,5.6), std(0x4c6a35,{side:THREE.DoubleSide}), x,-.27,z); m.rotation.x=-Math.PI/2; m.rotation.z=R(0,6); m.castShadow=false; }
  for(let i=0;i<220;i++){ const a=R(-1.2,3), r=POND.r+R(-.5,.5), x=POND.x+Math.cos(a)*r, z=POND.z+Math.sin(a)*r/1.15, h=R(.5,1.2); const m=add(new THREE.ConeGeometry(.03,h,4), std(0x7d9a4a), x, ground(x,z)+h/2-.05, z); m.rotation.z=R(-.2,.2); m.castShadow=false; }
  // the trees: thick at the back and the sides, a clearing round you, low in front
  const trees=[]; for(let n=0;n<700&&trees.length<95;n++){ const a=R(0,6.283), r=Math.sqrt(rnd())*(rim(a)-1), x=Math.cos(a)*r, z=Math.sin(a)*r;
    if(pondDist(x,z)<POND.r+1 || clearing(x,z,[[0,0,5],[3.5,-2,2.5]]) || pathDist(x,z)<1.3 || (x<-9.8&&z<5.5) || trees.some(([a,b])=>Math.hypot(x-a,z-b)<1.7)) continue;
    const front=z>4; if(front && rnd()<.7) continue; trees.push([x,z]); const s=front?R(.45,.65):R(.75,1.2); if(rnd()<.55) pine(x,z,s); else broadleaf(x,z,s); }
  // the elder tree
  { const x=4.6, z=-8.6, y=ground(x,z)-.3, bark=std(0x4a3626);
    add(new THREE.CylinderGeometry(.75,1.5,6.4,9), bark, x,y+3.2,z);
    for(let i=0;i<7;i++){ const a=i/7*6.283, m=add(new THREE.CylinderGeometry(.14,.5,2.4,6), bark, x+Math.cos(a)*1.4, y+.4, z+Math.sin(a)*1.4); m.rotation.set(Math.sin(a)*1.15,0,-Math.cos(a)*1.15); }
    for(let i=0;i<5;i++){ const a=i/5*6.283, m=add(new THREE.CylinderGeometry(.18,.42,3.2,6), bark, x+Math.cos(a)*1.2, y+6.8, z+Math.sin(a)*1.2); m.rotation.set(Math.sin(a)*.75,0,-Math.cos(a)*.75); }
    for(let i=0;i<20;i++){ const a=R(0,6.283), r=R(0,3.6); add(new THREE.IcosahedronGeometry(R(1.1,1.9),0), std(C(0x2f7a6a).lerp(C(0x6fae62),rnd())), x+Math.cos(a)*r, y+R(7.4,9.8)-r*.25, z+Math.sin(a)*r*.7); }
    for(let i=0;i<16;i++) add(new THREE.OctahedronGeometry(.14), glowMat(0xffe28a,1.2), x+R(-3.4,3.4), y+R(5.6,7.6), z+R(-1.6,2.4));
    add(new THREE.BoxGeometry(.7,1.2,.2), glowMat(0x8fffd0,.9), x,y+1,z+1.36); }
  for(const [x,z,s] of [[7.4,-3.2,1.4],[8.8,-1.4,.9],[-2,-7.5,1]]){ const y=ground(x,z); add(new THREE.CylinderGeometry(.22*s,.34*s,1.8*s,8), std(0xe8dcc0), x,y+.9*s,z); const cap=add(new THREE.SphereGeometry(1*s,12,6,0,6.283,0,1.45), std(0x8a4a8c,{emissive:0x35154a}), x,y+1.7*s,z); cap.scale.y=.75; add(new THREE.CylinderGeometry(.98*s,.9*s,.1,12), glowMat(0x7fe8d0,.5), x,y+1.76*s,z);
    for(let i=0;i<7;i++){ const a=i/7*6.283, e=i%2?.55:.95; add(new THREE.SphereGeometry(.11*s,6,4), glowMat(0xffe8c0,.7), x+Math.cos(a)*Math.sin(e)*s, y+1.7*s+Math.cos(e)*.75*s, z+Math.sin(a)*Math.sin(e)*s); } }
  crystals(-8.6,3.4,0x6fe8ff,7,2); crystals(-9,-4.4,0xa98bff,6,1.8);
  const lights=wisps(34,0x9fffe0,()=>[R(-8,8),R(1,4),R(-8,7)],.42);
  campfire(3.5,-2,1);
  for(const [x,z,ry] of [[5.2,-1,1.2],[2.6,-3.9,-.3]]){ add(new THREE.CylinderGeometry(.28,.3,2,8), std(0x5a4028), x,ground(x,z)+.3,z).rotation.set(0,ry,Math.PI/2); }
  for(let i=0;i<40;i++){ const x=R(-4,10), z=R(-8,9); if(!onIsland(x,z)||pondDist(x,z)<POND.r+.5) continue; const y=ground(x,z); add(new THREE.CylinderGeometry(.03,.045,.22,5), std(0xe8dcc0), x,y+.1,z); add(new THREE.SphereGeometry(.11,8,5,0,6.283,0,1.57), std(rnd()<.6?0xc0432c:0xd09a3c), x,y+.2,z); }
  scatterRocks(45,0x6f6a5c);
  return { top:topMesh, water, grass:g, anim:t=>{ lights(t); for(const m of mist){ const u=(t*.45+m.o)%1, s=1+u*2.2; m.s.position.set(-9+m.dx+u*.8, -.1+u*1.6, -.75+m.dz*(.6+u*.6)); m.s.scale.set(s,s*.7,1); m.s.material.opacity=.55*(1-u); } } };
}
function y0(h){ return h*.05; }

// ---- ruins in the mountains
function crag(x,z,r,h){ const y=ground(Math.max(-9,Math.min(9,x)),Math.max(-9,z))-.6;
  const rock=new THREE.ConeGeometry(r,h,9,6), p=rock.attributes.position, jit=(v)=>{ const n=hash(Math.round((v.x+x)*7), Math.round((v.y+v.z+z)*7)); return 1+(n-.5)*.4; };
  const col=[]; for(let i=0;i<p.count;i++){ const v=new THREE.Vector3().fromBufferAttribute(p,i), k=v.y>h*.49?1:jit(v); p.setXYZ(i,v.x*k,v.y,v.z*k);
    const up=(v.y+h/2)/h, c=C(0x4a4e60).lerp(C(0x6f7488),hash(Math.round(v.x*5),Math.round(v.z*5))); c.lerp(C(0xf2f5fb), smooth(.5,.68,up+(hash(Math.round(v.x*3),Math.round(v.z*3))-.5)*.28)); col.push(c.r,c.g,c.b); }
  rock.setAttribute('color',new THREE.Float32BufferAttribute(col,3));
  add(rock, new THREE.MeshStandardMaterial({vertexColors:true,flatShading:true,roughness:1}), x,y+h/2,z); }
function buildRuins(){
  const topMesh=land_(v=>{ const p=pondDist(v.x,v.z); const c=C(0xbcc8d8).lerp(C(0xeef2f8),fbm(v.x*.3,v.z*.3)); c.lerp(C(0x8c8f9a),1-smooth(.6,1.5,pathDist(v.x,v.z))); c.lerp(C(0x6f7384), Math.max(0,fbm(v.x*.8+4,v.z*.8)-.62)*3); c.lerp(C(0x5d6a7c),1-smooth(POND.r-.2,POND.r+.6,p)); return c; }, 0x8d97a8, 0x24263a);
  const g=blades(3500,0x8a8468,0xbdb394,(x,z)=>clearing(x,z,[[-3,-5,5]])); root.add(g);
  // the peaks behind
  for(const [x,z,r,h] of [[-9.5,-8,4.6,11],[-4,-11.5,4.2,14],[2,-12,4,9.5],[7.5,-9.5,4.8,12.5],[12,-4,3,7],[-12.5,-2,2.8,6]]) crag(x,z,r,h);
  const ice=new THREE.Mesh(new THREE.CircleGeometry(POND.r+.5,60), new THREE.MeshStandardMaterial({color:0x8fb9d8,roughness:.45,metalness:.1})); ice.rotation.x=-Math.PI/2; ice.position.set(POND.x,-.33,POND.z); ice.receiveShadow=true; root.add(ice);
  const stone=std(0x8a8c96), snow=std(0xeef3fa), gy=(x,z)=>ground(x,z), A=0x8a8c96, B=0x5d606e;
  // broken walls: piers of different heights, snow on each top
  const wall=(x0,z0,x1,z1,hs)=>{ const n=hs.length, len=Math.hypot(x1-x0,z1-z0)/n, ry=-Math.atan2(z1-z0,x1-x0);
    hs.forEach((h,i)=>{ const t=(i+.5)/n, x=x0+(x1-x0)*t, z=z0+(z1-z0)*t, y=gy(x,z)-.3, nx=Math.sin(ry)*.34, nz=Math.cos(ry)*.34;
      add(new THREE.BoxGeometry(len,h,.6), std(0x3c3e48), x,y+h/2,z).rotation.y=ry; courses([[x+nx,z+nz,ry,len,y,h],[x-nx,z-nz,ry+Math.PI,len,y,h]], A, B);
      add(new THREE.BoxGeometry(len*.95,.16,.8), snow, x,y+h+.08,z).rotation.y=ry; }); };
  wall(-10,-3.5,-6,-6,[1.4,3.8,4.6,2.2]); wall(-6,-6,-3.8,-6.4,[4.8]); wall(.2,-6.4,5,-6,[3.4,4.4,2.6,1.2,.7]); wall(-10,-3.5,-10.5,1,[2.6,1.5,.8]); wall(5,-6,7.5,-3,[1.2,.6]);
  // the arch that still stands
  for(const x of [-3.4,-.2]){ keep(x,-6.4,1,4.2,gy(x,-6.4)-.3,A,B); add(new THREE.BoxGeometry(1.25,.25,1.25), stone, x,gy(x,-6.4)+4,-6.4); }
  { const y=gy(-1.8,-6.4)+4; add(new THREE.TorusGeometry(1.6,.36,7,22,Math.PI), stone, -1.8,y,-6.4); add(new THREE.TorusGeometry(1.95,.13,5,22,Math.PI*.86), snow, -1.8,y+.05,-6.4).rotation.z=.22; }
  for(let i=0;i<3;i++) add(new THREE.BoxGeometry(5.6-i*.7,.3,2.6-i*.5), stone, -1.8, gy(-1.8,-4.6)+i*.28-.1, -4.8);
  // columns, standing and fallen
  for(const [x,z,h] of [[-7,-.5,3.6],[-7,2,2.2],[2.6,-2.6,4],[2.8,0,1.3],[-5,-2.6,1.8]]){ const y=gy(x,z); add(new THREE.BoxGeometry(.85,.3,.85), stone, x,y+.1,z); add(new THREE.CylinderGeometry(.27,.33,h,9), stone, x,y+h/2+.2,z); add(new THREE.BoxGeometry(.72,.2,.72), h>3?stone:snow, x,y+h+.3,z); }
  for(const [x,z,ry,l] of [[3.2,-3.4,.6,2.4],[-6,3.6,-1,1.4],[1.2,2.2,1.9,.7]]) add(new THREE.CylinderGeometry(.3,.3,l,9), stone, x,gy(x,z)+.26,z).rotation.set(0,ry,Math.PI/2);
  for(let i=0;i<70;i++){ const c=[[-8,-4],[-3,-5],[2,-5],[3,-2],[-9,0],[6,-4]][i%6], x=c[0]+R(-1.6,1.6), z=c[1]+R(-1.2,1.6), s=R(.18,.55), m=add(new THREE.BoxGeometry(s*1.5,s*.8,s), std(C(B).lerp(C(A),rnd())), x,gy(x,z)+s*.25,z); m.rotation.set(R(-.4,.4),R(0,6),R(-.4,.4)); }
  for(const x of [-4.2,.6]){ const y=gy(x,-3); add(new THREE.CylinderGeometry(.14,.22,1,7), stone, x,y+.5,-3); add(new THREE.CylinderGeometry(.46,.22,.3,9), std(0x3a3238), x,y+1.1,-3); if(x<0) fire(x,y+1.2,-3,.7,16,12,true); }
  // the rune circle before the arch, and stones that will not fall
  const rune=glowMat(0x6fd8ff,1.3);
  for(const r of [1.5,2.1]) add(new THREE.TorusGeometry(r,.05,5,48), rune, -1.8,gy(-1.8,-2)+.16,-2).rotation.x=Math.PI/2;
  for(let i=0;i<10;i++){ const a=i/10*6.283; add(new THREE.BoxGeometry(.14,.05,.42), rune, -1.8+Math.cos(a)*1.8, gy(-1.8,-2)+.17, -2+Math.sin(a)*1.8).rotation.y=-a; }
  const hover=Array.from({length:9},(_,i)=>{ const m=add(new THREE.DodecahedronGeometry(R(.3,.7),0), std(C(B).lerp(C(A),rnd())), -1.8+R(-3.2,3.2), R(6.6,9.6), -6.4+R(-1.2,1.2)); return {m,y:m.position.y,o:R(0,6)}; });
  const heart=add(new THREE.OctahedronGeometry(.55), glowMat(0x6fd8ff,1.6), -1.8,8,-6.4); heart.scale.y=1.7;
  { const glow=sprite(dot('rgba(140,220,255,.6)','rgba(60,150,255,0)')); glow.position.set(-1.8,8,-6.4); glow.scale.setScalar(6); root.add(glow); }
  // the guardian, a stone king with his sword point down
  { const x=5.6, z=.4, y=gy(x,z)-.2, m=std(0x767a8c); add(new THREE.BoxGeometry(2.2,.9,1.8), stone, x,y+.45,z); const g_=new THREE.Group(); g_.position.set(x,y+.9,z); g_.rotation.y=-.35; g_.scale.setScalar(1.25); root.add(g_);
    add(new THREE.CylinderGeometry(.55,.85,2.6,7), m, 0,1.3,0,g_); add(new THREE.BoxGeometry(1.5,.8,.8), m, 0,2.9,0,g_); add(new THREE.IcosahedronGeometry(.42,0), m, 0,3.65,0,g_);
    for(let i=0;i<5;i++) add(new THREE.ConeGeometry(.09,.34,4), snow, Math.cos(i/5*6.283)*.3,4.1,Math.sin(i/5*6.283)*.3,g_);
    for(const k of [-1,1]) add(new THREE.BoxGeometry(.3,1.3,.34), m, k*.62,2.3,.35,g_).rotation.set(-.7,0,k*.4);
    add(new THREE.BoxGeometry(.2,2.7,.08), std(0xc4ccda), 0,1.3,.85,g_); add(new THREE.BoxGeometry(.9,.14,.14), stone, 0,2.55,.85,g_);
    for(const k of [-.16,.16]) add(new THREE.SphereGeometry(.06,6,4), rune, k,3.7,.38,g_); }
  crystals(-9.5,5,0x7fd8ff,7,2.2); crystals(10,-6,0xa98bff,6,2); crystals(-8,-7,0x7fd8ff,5,1.6);
  const fly=dragon(0,11.6,-4,11,0xd4ecff);
  const bark=std(0x2f2a30);
  for(const [x,z,s] of [[10,0,1.1],[-11,3,1],[-6,8,.8],[9,8,.9]]){ const y=gy(x,z); if(!onIsland(x,z)) continue; add(new THREE.CylinderGeometry(.1*s,.24*s,3*s,6), bark, x,y+1.5*s,z); for(let i=0;i<6;i++){ const l=R(.8,1.5)*s, b=new THREE.Group(); b.position.set(x,y+R(1.4,3)*s,z); b.rotation.set(0,R(0,6.28),R(.5,1.15)); root.add(b); add(new THREE.CylinderGeometry(.02*s,.07*s,l,5), bark, 0,l/2,0,b); } }
  for(const [x,z,s] of [[9,-2.5,.9],[10.5,3,.7],[-9,5,.8],[8,-4.5,.7]]){ const y=gy(x,z); add(new THREE.CylinderGeometry(.14*s,.22*s,1.2*s,6), bark, x,y+.5*s,z);
    for(let i=0;i<4;i++){ add(new THREE.ConeGeometry((1.35-i*.23)*s,1.25*s,9), std(0x2c4a4a), x,y+(1.3+i*.62)*s,z); add(new THREE.ConeGeometry((.98-i*.18)*s,.62*s,9), snow, x,y+(1.68+i*.62)*s,z); } }
  scatterRocks(60,0xaeb8c8);
  const n=1400, pos=new Float32Array(n*3), seeds=Array.from({length:n},()=>[R(-17,17),R(0,18),R(-17,17),R(0,6.28)]);
  const sg=new THREE.BufferGeometry(); sg.setAttribute('position',new THREE.BufferAttribute(pos,3));
  const flakes=new THREE.Points(sg,new THREE.PointsMaterial({map:dot('#fff','rgba(255,255,255,0)'),size:.17,transparent:true,depthWrite:false,opacity:.85})); flakes.frustumCulled=false; root.add(flakes);
  return { top:topMesh, water:ice, grass:g, anim:t=>{ fly(t); heart.rotation.y=t*.8; heart.position.y=8+Math.sin(t*.9)*.3; for(const h of hover){ h.m.position.y=h.y+Math.sin(t*.7+h.o)*.3; h.m.rotation.y=t*.15+h.o; } seeds.forEach((s,i)=>{ pos[i*3]=s[0]+Math.sin(t*.6+s[3])*.8; pos[i*3+1]=18-((s[1]+t*.9)%18); pos[i*3+2]=s[2]+Math.cos(t*.5+s[3])*.8; }); sg.attributes.position.needsUpdate=true; } };
}
const BUILT=[];
const base0=root;                    // the trees and rocks every one of the three islands shares
[buildCity,buildForest,buildRuins].forEach((fn,i)=>{ use(i); root=new THREE.Group(); root.visible=i===0; scene.add(root); fires=[]; const b=fn(); BUILT.push({group:root,fires,...b}); });
use(0); root=BUILT[0].group; fires=BUILT[0].fires;
let CUR=BUILT[0], isle=0;

// ---- the fourth island, built from a picture (yours.js): made again whenever the picture or its colours change
let yoursRoot=new THREE.Group();
const yours=makeYours({THREE, C, fbm, smooth, ground, pathDist, pondDist, root:()=>yoursRoot, land:land_, blades, water:waterDisc, rocks:scatterRocks});
function buildYours(){
  if(BUILT[3]){ const b=BUILT[3]; scene.remove(b.group); b.group.traverse(o=>{ if(o.geometry) o.geometry.dispose(); }); }
  const T=ISLES[3], s=yours.scene;
  T.pond=s.pond?{...s.pond}:{x:0,z:40,r:.5}; T.path=s.path.map(p=>[...p]);
  T.tint={snow:0xd8e4ff, sand:0xfff0d8, autumn:0xfff4e4}[s.pal]||0xffffff; T.flies=s.pal==='green'||s.pal==='autumn';
  use(3); root=yoursRoot=new THREE.Group(); scene.add(root); fires=[];
  BUILT[3]={group:root, fires, ...yours.build()};
  root.visible=isle===3; use(isle); root=BUILT[isle].group; fires=BUILT[isle].fires;
}
buildYours();

// ---- sky and light, by the hour
const skyU={hi:{value:C(0)}, lo:{value:C(0)}, sunDir:{value:new THREE.Vector3()}, sunCol:{value:C(0)}};
const sky=new THREE.Mesh(new THREE.SphereGeometry(300,32,20), new THREE.ShaderMaterial({uniforms:skyU, side:THREE.BackSide, depthWrite:false, fog:false,
  vertexShader:`varying vec3 d; void main(){ d=normalize(position); gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.); }`,
  fragmentShader:`uniform vec3 hi, lo, sunCol, sunDir; varying vec3 d;
    float h(vec2 p){ return fract(sin(dot(p,vec2(12.9,78.2)))*43758.5); }
    float n(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h(i),h(i+vec2(1,0)),f.x), mix(h(i+vec2(0,1)),h(i+1.),f.x), f.y); }
    void main(){ vec3 v=normalize(d); vec3 c=mix(lo,hi,smoothstep(-.55,.25,v.y));
      vec2 p=vec2(atan(v.z,v.x)*3., v.y*9.); float cl=n(p)*.55+n(p*2.3)*.3+n(p*5.)*.15;
      c=mix(c, mix(lo,sunCol,.45)*1.15, smoothstep(.5,.85,cl)*.6);
      c+=sunCol*pow(max(dot(v,normalize(sunDir)),0.),6.)*.35; gl_FragColor=vec4(c,1.); }`}));
scene.add(sky);
const hemi=new THREE.HemisphereLight(0xffffff,0x333333,1); scene.add(hemi);
const sun=new THREE.DirectionalLight(0xffffff,2); sun.castShadow=true; sun.shadow.mapSize.set(2048,2048);
Object.assign(sun.shadow.camera,{left:-19,right:19,top:19,bottom:-19,near:5,far:90}); sun.shadow.bias=-.0006; sun.shadow.normalBias=.03; scene.add(sun);

const KEYS=[ // hour, sky top, sky low, sun colour, sun strength, sun height, sky light, ground light, fill strength, grade tint
  [0.0,  0x060914, 0x141c34, 0x7f98d8,  .7, .8,  0x3a5086, 0x10131f, .8,  [.87,.95,1.15]],
  [4.5,  0x0c1228, 0x24304e, 0x8fa4dc,  .8, .45, 0x44598e, 0x171a28, .85, [.9,.96,1.12]],
  [5.8,  0x5a6aa0, 0xf0a890, 0xffa070, 2.0, .12, 0xa8a4c8, 0x4a4040, 1.0, [1.05,.98,.98]],
  [7.5,  0x78a8d8, 0xe8d8c0, 0xffe0b0, 3.2, .45, 0xbcd0ee, 0x66583e, 1.2, [1.03,1.0,.95]],
  [12.5, 0x4f8ed8, 0xc4dcec, 0xfffaf0, 3.6, 1.25,0xc4dcf8, 0x746448, 1.35,[1.0,1.0,1.0]],
  [16.0, 0x6d9bd0, 0xd8d6c8, 0xfff0d0, 3.4, .85, 0xbdd4f0, 0x6a5a40, 1.3, [1.02,1.0,.96]],
  [18.4, 0x8d88b4, 0xe9b28c, 0xffb968, 3.6, .34, 0xc4b0cc, 0x5c4530, 1.0, [1.06,.99,.9]],
  [19.8, 0x353c68, 0xa5688a, 0xff7a58, 1.5, .14, 0x7d84b8, 0x35303a, 1.0, [1.02,.96,1.02]],
  [21.0, 0x111a34, 0x2c3b5c, 0x8fa8e0,  .9, .55, 0x50689a, 0x1c2030, .95, [.92,.98,1.1]],
  [23.0, 0x070b1a, 0x161f38, 0x7f98d8,  .7, .75, 0x3a5086, 0x10131f, .8,  [.88,.96,1.14]],
  [24.0, 0x060914, 0x141c34, 0x7f98d8,  .7, .8,  0x3a5086, 0x10131f, .8,  [.87,.95,1.15]] ];
const grade=new THREE.Vector3(1,1,1); let night=0;
function setHour(h){
  let i=0; while(i<KEYS.length-2 && h>KEYS[i+1][0]) i++;
  const a=KEYS[i], b=KEYS[i+1], t=Math.min(1,Math.max(0,(h-a[0])/(b[0]-a[0])));
  const mc=k=>C(a[k]).lerp(C(b[k]),t), mn=k=>a[k]+(b[k]-a[k])*t;
  skyU.hi.value.copy(mc(1)); skyU.lo.value.copy(mc(2)); sun.color.copy(mc(3)); skyU.sunCol.value.copy(mc(3));
  sun.intensity=mn(4); const e=mn(5), az=-2.45; sun.position.set(Math.cos(az)*Math.cos(e), Math.sin(e), Math.sin(az)*Math.cos(e)).multiplyScalar(-1); sun.position.x*=-1; sun.position.z*=-1; sun.position.set((h>5&&h<12.5?.9:-.9)*Math.cos(e), Math.sin(e), -Math.cos(e)*.3).multiplyScalar(40);
  skyU.sunDir.value.copy(sun.position).normalize();
  hemi.color.copy(mc(6)); hemi.groundColor.copy(mc(7)); hemi.intensity=mn(8)*1.5;
  grade.set(...a[9].map((v,k)=>(v+(b[9][k]-v)*t)*ISLES[isle].grade[k]));
  const tint=C(ISLES[isle].tint); skyU.hi.value.multiply(tint); skyU.lo.value.multiply(tint); hemi.color.multiply(tint);
  scene.fog.color.copy(skyU.lo.value);
  night=Math.max(smooth(19.2,21.2,h), 1-smooth(4.8,6.4,h));
  const lamps=Math.max(smooth(17.8,19.6,h), 1-smooth(5.4,7,h)), flyers=Math.max(smooth(18.6,20.4,h), 1-smooth(4.5,5.8,h));
  waterMat.uniforms.sky.value.copy(skyU.lo.value).lerp(skyU.hi.value,.4).multiplyScalar(1.15);
  waterMat.uniforms.deep.value.set(0x123236).multiplyScalar(1-night*.65);
  clouds.forEach(c=>c.s.material.color.copy(skyU.lo.value).lerp(skyU.sunCol.value,.35).lerp(C(0xffffff),.45-night*.4).multiplyScalar(1.12-night*.4));
  stars.material.opacity=night; flies.material.opacity=ISLES[isle].flies?flyers:0;
  windowMat.color.set(0x5a4a38).lerp(C(0xffc56b), lamps).multiplyScalar(1+night*.8);
  const hh=Math.floor(h), mm=Math.floor((h-hh)*60); document.getElementById('clock').textContent=`${hh}:${String(mm).padStart(2,'0')}`;
}

// ---- the lens: soft focus above and below, then colour
const target=new THREE.WebGLRenderTarget(1,1,{type:THREE.HalfFloatType, samples:4}), mid=new THREE.WebGLRenderTarget(1,1,{type:THREE.HalfFloatType});
const quadCam=new THREE.OrthographicCamera(-1,1,1,-1,0,1), quad=new THREE.Scene();
const vs=`varying vec2 u; void main(){ u=uv; gl_Position=vec4(position.xy,0.,1.); }`;
const blurFn=`uniform sampler2D tex; uniform vec2 px; uniform float amt; varying vec2 u;
  vec3 blur(vec2 dir){ float r=smoothstep(.1,.44,abs(u.y-.5))*amt; vec3 s=vec3(0.); float w=0.;
    for(int i=-8;i<=8;i++){ float g=exp(-float(i*i)/28.); s+=texture2D(tex,u+dir*px*float(i)*r).rgb*g; w+=g; } return s/w; }`;
const passA=new THREE.ShaderMaterial({uniforms:{tex:{value:null},px:{value:new THREE.Vector2()},amt:{value:1}}, vertexShader:vs, fragmentShader:blurFn+`void main(){ gl_FragColor=vec4(blur(vec2(1.,0.)),1.); }`, depthTest:false});
const passB=new THREE.ShaderMaterial({uniforms:{tex:{value:null},px:{value:new THREE.Vector2()},amt:{value:1},grade:{value:grade}}, vertexShader:vs, depthTest:false,
  fragmentShader:blurFn+`uniform vec3 grade;
  vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.); }
  void main(){ vec3 c=blur(vec2(0.,1.));
    vec3 glow=vec3(0.); for(int i=0;i<12;i++){ float a=float(i)*.5236; glow+=max(texture2D(tex,u+vec2(cos(a),sin(a))*px*14.).rgb-.75,0.); } c+=glow*.06;
    c=aces(c*grade*1.05); float l=dot(c,vec3(.3,.6,.1)); c=mix(vec3(l),c,1.08);
    c*=1.-.32*smoothstep(.35,.85,length((u-.5)*vec2(1.1,1.)));
    c=pow(c,vec3(1./2.2)); c+=(fract(sin(dot(gl_FragCoord.xy,vec2(12.9,78.2)))*43758.5)-.5)/255.;
    gl_FragColor=vec4(c,1.); }`});
const screen=new THREE.Mesh(new THREE.PlaneGeometry(2,2), passA); screen.frustumCulled=false; quad.add(screen);

// ---- camera
const VIEWS={ island:{t:[0,1.2,0], d:96, el:.5, az:.42}, tower:{t:[-5,4.4,-5], d:52, el:.22, az:.15}, dock:{t:[2.4,.6,4.6], d:36, el:.46, az:-.12} };
const want={t:new THREE.Vector3(...VIEWS.island.t), d:VIEWS.island.d, el:VIEWS.island.el, az:VIEWS.island.az};
const cur={t:want.t.clone(), d:want.d, el:want.el, az:want.az};
const views=[...document.querySelectorAll('[data-view]')];
views.forEach(b=>b.onclick=()=>{ const v=VIEWS[b.dataset.view]; want.t.set(...v.t); want.d=v.d; want.el=v.el; want.az=v.az; views.forEach(o=>o.setAttribute('aria-pressed', o===b)); draw(); });
const pointers=new Map(); let touched=0, pinch=0;
canvas.onpointerdown=e=>{ pointers.set(e.pointerId,[e.clientX,e.clientY]); canvas.setPointerCapture(e.pointerId); pinch=0; };
canvas.onpointerup=canvas.onpointercancel=e=>{ pointers.delete(e.pointerId); pinch=0; };
canvas.onpointermove=e=>{ const p=pointers.get(e.pointerId); if(!p) return; touched=performance.now();
  if(pointers.size===1){ want.az-=(e.clientX-p[0])*.006; want.el=Math.min(1.25,Math.max(.06,want.el+(e.clientY-p[1])*.004)); }
  pointers.set(e.pointerId,[e.clientX,e.clientY]);
  if(pointers.size===2){ const [a,b]=[...pointers.values()], d=Math.hypot(a[0]-b[0],a[1]-b[1]); if(pinch) want.d=Math.min(150,Math.max(20,want.d*pinch/d)); pinch=d; }
};
canvas.addEventListener('wheel', e=>{ e.preventDefault(); touched=performance.now(); want.d=Math.min(150,Math.max(20,want.d*Math.exp(e.deltaY*.001))); }, {passive:false});

// ---- controls
const still=matchMedia('(prefers-reduced-motion: reduce)').matches;
let soft=true, low=false, spin=false;
const toggle=(id,get,set)=>{ const b=document.getElementById(id); b.setAttribute('aria-pressed',get()); b.onclick=()=>{ set(!get()); b.setAttribute('aria-pressed',get()); size(); draw(); }; };
toggle('soft',()=>soft,v=>soft=v);
toggle('low',()=>low,v=>{ low=v; BUILT.forEach(b=>{ b.grass.full??=b.grass.count; b.grass.count=v?Math.round(b.grass.full/3):b.grass.full; }); renderer.shadowMap.enabled=!v; scene.traverse(o=>{ if(o.material) o.material.needsUpdate=true; }); });
const hour=document.getElementById('hour');

function size(){
  const w=innerWidth, h=innerHeight, dpr=low?Math.min(1,devicePixelRatio)*.75:Math.min(devicePixelRatio,1.6);
  renderer.setPixelRatio(dpr); renderer.setSize(w,h,false);
  camera.aspect=w/h; camera.fov = w/h<1 ? Math.min(40, 19/Math.pow(w/h,.8)) : 19; if(w>760) camera.setViewOffset(w,h,90,0,w,h); else camera.clearViewOffset();
  camera.updateProjectionMatrix();
  target.setSize(Math.round(w*dpr),Math.round(h*dpr)); mid.setSize(Math.round(w*dpr),Math.round(h*dpr));
  const k=Math.max(1,h*dpr/800); passA.uniforms.px.value.set(k/(w*dpr),k/(h*dpr)); passB.uniforms.px.value.copy(passA.uniforms.px.value);
}
addEventListener('resize',()=>{ size(); draw(); });

let t=4;
function draw(){
  uTime.value=t; CUR.anim(t);
  if(spin && performance.now()-touched>4000) want.az+=.0009;
  const k=.09; cur.t.lerp(want.t,k); cur.d+=(want.d-cur.d)*k; cur.el+=(want.el-cur.el)*k; cur.az+=(want.az-cur.az)*k;
  camera.position.set(Math.sin(cur.az)*Math.cos(cur.el), Math.sin(cur.el), Math.cos(cur.az)*Math.cos(cur.el)).multiplyScalar(cur.d).add(cur.t);
  camera.lookAt(cur.t); sky.position.copy(camera.position);
  scene.fog.near=cur.d+8; scene.fog.far=cur.d+150;
  for(const f of fires){
    const fl=.82+.18*(noise(t*7+f.ph,1)+noise(t*17,f.ph))/2*2-.1;
    f.light.intensity=f.power*fl*(.35+.9*night+.25); f.glow.scale.setScalar(f.size*4.2*fl); f.glow.material.opacity=.25+.55*night;
    for(const q of f.tongues){ const u=(t*1.3+q.o*3)%1, s=f.size*(.75*(1-u)+.1); q.s.position.set(f.x+q.dx*f.size*(1-u)+Math.sin(t*6+q.o*9)*.05, f.y+u*f.size*1.15, f.z+q.dz*f.size*(1-u)); q.s.scale.set(s*.7,s*1.15,1); q.s.material.opacity=.85*(1-u*u); }
  }
  embers.visible=fires.length>0;
  if(fires.length){ const p=embers.geometry.attributes.position, f=fires.reduce((a,b)=>b.size>a.size?b:a); for(let i=0;i<p.count;i++){ const u=(t*.22+i/p.count*3.7)%1; p.setXYZ(i, f.x+Math.sin(i*7+t+u*5)*(.15+u*.8), f.y+u*4.6, f.z+Math.cos(i*3+t*.7+u*4)*(.15+u*.8)); } p.needsUpdate=true; }
  { const p=flies.geometry.attributes.position; flyHome.forEach((h,i)=>p.setXYZ(i, h[0]+Math.sin(t*.5+h[3])*.7, h[1]+Math.sin(t*1.1+h[3]*2)*.35, h[2]+Math.cos(t*.4+h[3])*.7)); p.needsUpdate=true; }
  for(const c of clouds){ const a=c.a+t*c.v; c.s.position.set(Math.cos(a)*c.r, c.y, Math.sin(a)*c.r); }
  for(const f of floaters) f.m.position.y=f.y+Math.sin(t*.4+f.ph)*.4;
  for(const b of birds){ const a=t*.28+b.o*.35; b.g.position.set(-6+Math.cos(a)*b.r, 12.5+Math.sin(a*2+b.o)*.5, -5+Math.sin(a)*b.r); b.g.rotation.y=-a; b.g.visible=night<.5; const flap=Math.sin(t*8+b.o*4)*.6; b.g.children[0].rotation.y=flap; b.g.children[1].rotation.y=-flap; }

  renderer.setRenderTarget(target); renderer.render(scene,camera);
  const amt=soft?1.0:0;
  passA.uniforms.tex.value=target.texture; passA.uniforms.amt.value=amt; screen.material=passA; renderer.setRenderTarget(mid); renderer.render(quad,quadCam);
  passB.uniforms.tex.value=mid.texture; passB.uniforms.amt.value=amt; screen.material=passB; renderer.setRenderTarget(null); renderer.render(quad,quadCam);
}

// ======== the window: it shows and edits what the plugin holds; every sound and every random draw is the engine's
const J = window.__JUCE__.backend, send = o => J.emitEvent('cmd', o);
const N=16, F={on:0,cat:16,loop:32,lvl:48,den:64,rng:80,pit:96,at:112,when:128,x:144,z:160,lift:176,wid:192}, G={env:208,room:209,air:210,variation:211,activity:212,height:213,hour:214,island:215,earx:216,earz:217,yaw:218,level:219,ceiling:220};
const CATS=['Birds','Insects','Frogs, Night','Animals','Wind','Water','Rain','Foliage','Footsteps','Creaks','Metal','Voices','Fire','Machines','Bells','Impacts'];
const ENVS=['Open Field','Forest','Canyon','Cave','Hall','Swamp','Streets'];
const HUE=['#e8cf6a','#b8e06a','#7fd8a8','#d9a070','#cfd8e6','#5ec4e8','#8fb0e8','#9ccc65','#c9b08a','#b89a78','#b8c4cc','#f2a8b8','#ff9a3c','#a8a8c0','#c9a0e8','#ff6a5a'];
// shelf: name, category, loop, level, density, range, random in range, pitch, when, height
const KIND={ fire:['Campfire',12,0,0,40,9,0,15,0,.6], water:['Water',5,1,-3,12,14,0,0,0,.6], wind:['Wind',4,1,-6,4,60,0,0,0,9],
  birds:['Birds',0,0,0,8,24,1,35,1,4.5], insects:['Insects',1,0,-6,20,16,1,35,2,.6], bell:['Bell',14,0,0,1,60,0,5,0,.8], own:['Footsteps',8,0,0,10,16,1,35,0,.6] };
const LAYOUT=[
  [['fire',-1.7,-3.2,{lift:2}],['water',7,4.5],['bell',7,-9,{lift:8}],['own',-5.5,2,{cat:11,den:14,rng:16,lift:1.6}],['own',0,2,{cat:8,den:12,rng:14,lift:.1}],['birds',-8,-8,{lift:7}]],
  [['water',-8.8,-.8,{lvl:0,rng:24,lift:2}],['fire',3.5,-2],['birds',5,-7,{lift:6,rng:30}],['insects',-3,6],['wind',0,-9,{rng:60,lift:6}],['own',9,3,{cat:3,den:3,rng:20}]],
  [['wind',-4,-11,{rng:120,lift:10}],['fire',-4.2,-3,{lift:1.4}],['own',7.5,-9,{cat:3,den:2,rng:200,when:2,lift:8}],['own',3,-6,{cat:15,den:3,rng:14,lift:1}],['birds',9,-6,{lift:12,den:3,rng:60}],['bell',-1.8,-6.4,{lift:5}]] ];
let P=null, V={dots:[],log:[],flash:[],bed:[],files:[],fired:0,mode:0}, sel=null, ripples=[], seen=0, built=-1, dragging=false, HELP={};
const g=k=>P[G[k]], at=(k,i)=>P[F[k]+i];
// what was sent and not yet come back: a state built before it arrived must not put the old value back (the camera, a slider)
const sent=new Map();
const setp=(i,v)=>{ P[i]=v; sent.set(i,[v,performance.now()]); send({t:'set',i,v}); };
function unsent(now){ for(const [i,[v,at]] of sent){ if(Math.abs(P[i]-v)<=.501||now-at>600) sent.delete(i); else P[i]=v; } }
const act=f=>{ send({t:'begin'}); f(); send({t:'end'}); };   // several changes, one step of Undo
const has=i=>(V.files[i]||[]).length>0;
const set=(k,i,v)=>setp(F[k]+i,v), setG=(k,v)=>setp(G[k],v);
const items=()=>Array.from({length:N},(_,i)=>i).filter(i=>at('on',i)>.5);
const ear=()=>({x:g('earx'),z:g('earz')});
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const sw=c=>`<span class="sw" style="background:${HUE[c]}"></span>`;
const floor=(x,z)=>Math.max(ground(x,z),-.3);
const side=document.getElementById('side'), pins=document.getElementById('pins'), shelf=document.getElementById('shelf');

const ray=new THREE.Raycaster(), ptr=new THREE.Vector2(), v3=new THREE.Vector3();
const land=(cx,cy)=>{ const r=canvas.getBoundingClientRect(); ptr.set((cx-r.left)/r.width*2-1, 1-(cy-r.top)/r.height*2); ray.setFromCamera(ptr,camera); const h=ray.intersectObjects([CUR.top,CUR.water])[0]; return h?{x:Math.max(-20,Math.min(20,h.point.x)),z:Math.max(-20,Math.min(20,h.point.z))}:null; };
const project=(x,y,z)=>{ v3.set(x,y,z).project(camera); return [(v3.x+1)/2*innerWidth,(1-v3.y)/2*innerHeight]; };
const lineD=p=>p.map((q,i)=>(i?'L':'M')+q[0].toFixed(1)+' '+q[1].toFixed(1)).join('');
// direction and distance from the listener, as the engine works them out
function bearing(x,z){ const dx=x-g('earx'), dz=z-g('earz'), y=g('yaw')*Math.PI/180; return {d:Math.hypot(dx,dz), a:Math.atan2(dx*Math.cos(y)-dz*Math.sin(y), -(dx*Math.sin(y)+dz*Math.cos(y)))*180/Math.PI}; }
const sideName=(a,d)=>d<1.5?'all round':Math.abs(a)<30?'ahead':Math.abs(a)>150?'behind':(Math.abs(a)>112?'behind, ':Math.abs(a)<68?'ahead, ':'')+(a<0?'left':'right');
const ramp=(x,a,b)=>{ const t=Math.min(1,Math.max(0,(x-a)/(b-a))); return t*t*(3-2*t); };
// how awake a sound is at this hour (0..1): the same as awakeAt() in BiomeParams.h
const WHEN=['Day and night','Day only','Night only','Dawn','Morning','Midday','Afternoon','Dusk','Twilight','Midnight'];
function awakeAt(w,h){
  const gs=(c,sd)=>{ let d=Math.abs(h-c); d=Math.min(d,24-d); const v=Math.exp(-.5*d*d/(sd*sd)); return v<.02?0:v; };
  const day=ramp(h,5.3,6.3)*(1-ramp(h,19.7,20.7));
  return [1,day,1-day,gs(5.8,1.1),gs(8.5,1.8),gs(12.5,2.2),gs(15.5,2),gs(18.8,1.2),Math.max(gs(5.8,1),gs(18.8,1)),gs(0,1.8)][w]??1;
}
const awake=i=>awakeAt(at('when',i)|0, g('hour'));
function heard(i){ const b=bearing(at('x',i),at('z',i)), w=Math.max(0,Math.min(1,2*(1-b.d/at('rng',i)))), loop=at('loop',i)>.5;
  const gain=at('lvl',i)>-48?w*(loop?awake(i):awake(i)>0?4/(4+b.d):0):0; return {d:b.d, side:sideName(b.a,b.d), db:gain>0?20*Math.log10(gain)+at('lvl',i):-Infinity}; }

// ---- panels
const GROUND=[2,3,8,11,12,13];   // the categories that stay on the ground (kGrounded in BiomeDsp.h)
const BOUND=['cat','loop','lvl','den','pit','at','rng','when','wid','lift'];
const UNIT={lift:' m',lvl:' dB',den:' /min',rng:' m',pit:' %',wid:' %',room:' %',air:' %',variation:' %',activity:' %',height:' %',level:' dB',ceiling:' dB'};
const shown=(k,v)=>k==='lvl'&&+v<=-48?'Off':Math.round(v*10)/10+UNIT[k];
const tip=k=>esc(HELP[k]||'');
const slider=(k,label,min,max,val,step=1)=>`<label for="c_${k}" title="${tip(k)}"><span>${label}</span><input type="range" id="c_${k}" min="${min}" max="${max}" step="${step}" value="${val}"><output>${shown(k,val)}</output></label>`;
const menu=(k,label,opts,val)=>`<label for="c_${k}" title="${tip(k)}"><span>${label}</span><select id="c_${k}">${opts.map((t,v)=>`<option value="${v}"${v===(val|0)?' selected':''}>${t}</option>`).join('')}</select></label>`;
function bind(k,index){ const e=side.querySelector('#c_'+k); if(!e) return;
  e.onpointerdown=()=>{ dragging=true; send({t:'begin',i:index}); }; e.onpointerup=e.onpointercancel=()=>{ dragging=false; send({t:'end',i:index}); };
  e[e.tagName==='SELECT'?'onchange':'oninput']=()=>{ setp(index,+e.value); if(e.nextElementSibling) e.nextElementSibling.value=shown(k,e.value); if(e.tagName==='SELECT') panel(); }; }
let shape='', logOn=false;
const logb=document.getElementById('logb');
logb.onclick=()=>{ logOn=!logOn; logb.setAttribute('aria-pressed',logOn); choose(null); };
const sig=()=>sel===null?'place':[sel,at('cat',sel),at('loop',sel),(V.files[sel]||[]).join('|'),!!(V.loading||[])[sel]].join(',');
function panel(){
  shape=sig();
  side.hidden=sel===null&&!logOn;
  if(sel===null){
    side.innerHTML=`<h2>Heard now <small id="mode"></small></h2><div id="list"></div><h2>Last one-shots</h2><div id="log"></div>`;
  } else {
    const i=sel, c=at('cat',i)|0, loop=at('loop',i)>.5, files=V.files[i]||[];
    side.innerHTML=`<div class="row"><h2>${sw(c)} ${CATS[c]}</h2><button id="back" aria-label="Close">×</button></div><p id="now"></p>
      ${menu('cat','Category',CATS,c)}${menu('loop','Plays as',['One-shots','Loop'],at('loop',i))}
      ${slider('lvl','Level',-48,6,at('lvl',i))}
      ${loop?slider('wid','Width',0,100,at('wid',i)):slider('den','Density',0,120,at('den',i))+slider('pit','Pitch',0,100,at('pit',i))+menu('at','Plays at',['The middle','Random in range'],at('at',i))}
      ${slider('rng','Range',3,250,at('rng',i))}${slider('lift','Height',0,12,at('lift',i),.1)}${menu('when','When',WHEN,at('when',i))}
      <h2>Files</h2>${files.map(f=>`<div class="row"><span title="${esc(f)}">${esc(f)}</span></div>`).join('')||((V.loading||[])[i]?'':'<p>Nothing loaded, so this place is silent.</p>')}${(V.loading||[])[i]?'<p>Loading...</p>':''}
      <button id="addf">Load files...</button><button id="tiles">Tiles and folder...</button><button id="clear">Clear files</button><button id="del">Remove this sound</button>`;
    for(const k of BOUND) if(k!=='loop') bind(k,F[k]+i);
    // one-shots and loops keep their files differently: changing it empties the sound
    side.querySelector('#c_loop').onchange=e=>{ act(()=>{ send({t:'clear',s:i}); set('loop',i,+e.target.value); }); panel(); };
    side.querySelector('#back').onclick=()=>choose(null);
    side.querySelector('#addf').onclick=()=>send({t:'load',s:i});
    side.querySelector('#tiles').onclick=()=>send({t:'sounds'});
    side.querySelector('#clear').onclick=()=>act(()=>send({t:'clear',s:i}));
    side.querySelector('#del').onclick=()=>{ act(()=>{ send({t:'clear',s:i}); set('on',i,0); }); choose(null); };
  }
  refresh();
}
function refresh(){
  if(sel===null){
    const el=document.getElementById('list'); if(!el) return;
    document.getElementById('mode').textContent=['stereo','binaural','5.1','7.1'][V.mode]||'';
    const l=items().map(i=>({i,...heard(i)})).filter(o=>o.db>-60).sort((a,b)=>b.db-a.db);
    el.innerHTML=l.map(o=>`<div class="row"><span>${sw(at('cat',o.i)|0)} ${CATS[at('cat',o.i)|0]}${(V.files[o.i]||[]).length?'':' (no files)'}</span><span>${o.side}, ${Math.round(o.db)} dB</span></div>`).join('')||'<p>Nothing is within earshot.</p>';
    document.getElementById('log').innerHTML=V.log.map(o=>`<div class="shot"><div>${sw(at('cat',o.sound)|0)} ${esc(o.name||CATS[at('cat',o.sound)|0])}</div><p>${o.semis>0?'+':''}${o.semis.toFixed(1)} st, ${Math.round(o.db)} dB, ${sideName(o.az*180/Math.PI,o.dist)}${o.up?', from above':''}, ${Math.round(o.dist)} m</p></div>`).join('')||'<p>Waiting for the first one.</p>';
  } else { sync(sel); const s=document.getElementById('now'); if(s){ const h=heard(sel); s.textContent=!awake(sel)?'Asleep at this hour.':h.db>-60?`At the listener: ${h.side}, ${Math.round(h.db)} dB, ${Math.round(h.d)} m away.${awake(sel)<.95&&at('loop',sel)<.5?` Comes ${Math.round(awake(sel)*100)} % as often at this hour.`:''}`:`Out of earshot, ${Math.round(h.d)} m away.`; } }
}
// the panel's controls follow the plugin (Undo, automation, a preset), except while one is held
function sync(i){
  for(const k of BOUND){ const e=side.querySelector('#c_'+k); if(!e) continue;
    if(!dragging&&+e.value!==P[F[k]+i]){ e.value=P[F[k]+i]; if(e.nextElementSibling) e.nextElementSibling.value=shown(k,P[F[k]+i]); } }
  const h=side.querySelector('#c_lift'); if(!h) return;
  const ground=GROUND.includes(at('cat',i)|0), random=at('loop',i)<.5&&at('at',i)>.5;
  h.disabled=ground||random; h.nextElementSibling.value=ground?'Ground':random?'Random':shown('lift',at('lift',i));
}
function choose(i){ sel=i; panel(); }

// ---- tags on the island
const els=new Map();
function pin(key){ let b=els.get(key); if(b) return b; b=document.createElement('button'); b.className='pin'; pins.append(b); els.set(key,b);
  let start=null, moved=false; const ids=()=>key==='ear'?[G.earx,G.earz]:[F.x+key,F.z+key];
  b.onpointerdown=e=>{ start=[e.clientX,e.clientY]; moved=false; b.setPointerCapture(e.pointerId); };
  b.onpointermove=e=>{ if(!start) return; if(!moved&&Math.hypot(e.clientX-start[0],e.clientY-start[1])>4){ moved=true; dragging=true; ids().forEach(i=>send({t:'begin',i})); } if(!moved) return; touched=performance.now(); const p=land(e.clientX,e.clientY+22); if(!p) return; const [a,c]=ids(); setp(a,p.x); setp(c,p.z); };
  b.onpointerup=b.onpointercancel=()=>{ if(moved){ ids().forEach(i=>send({t:'end',i})); dragging=false; } start=null; };
  b.onclick=()=>{ if(!moved&&key!=='ear') choose(key); };
  return b; }

// ---- the shelf, the islands, the bar
function place(kind,x,z,more={}){ const free=Array.from({length:N},(_,n)=>n).filter(n=>at('on',n)<.5), i=free.find(n=>!has(n))??free[0]; if(i===undefined) return null;
  const k=KIND[kind]; if(has(i)) send({t:'clear',s:i});
  const v={cat:k[1],loop:k[2],lvl:k[3],den:k[4],rng:k[5],at:k[6],pit:k[7],when:k[8],lift:k[9],wid:100,x,z,...more,on:1};
  for(const f in v) set(f,i,v[f]); return i; }
const ghost=document.getElementById('ghost');
for(const k in KIND){ const b=document.createElement('button'); b.innerHTML=sw(KIND[k][1])+KIND[k][0]; shelf.append(b);
  let start=null, dragged=false;
  b.onpointerdown=e=>{ start=[e.clientX,e.clientY]; dragged=false; b.setPointerCapture(e.pointerId); };
  b.onpointermove=e=>{ if(!start||Math.hypot(e.clientX-start[0],e.clientY-start[1])<5) return; dragged=true; ghost.style.display='block'; ghost.textContent=KIND[k][0]; ghost.style.left=e.clientX+'px'; ghost.style.top=e.clientY+'px'; };
  const add=(x,z)=>act(()=>{ const i=place(k,x,z); if(i!==null) choose(i); });
  b.onpointerup=e=>{ ghost.style.display='none'; start=null; if(dragged){ const p=land(e.clientX,e.clientY); if(p) add(p.x,p.z); } };
  b.onclick=()=>{ if(!dragged) add(cur.t.x+Math.random()*4-2,cur.t.z+Math.random()*4-2); };
}
shelf.insertAdjacentHTML('beforeend','<button id="layout" title="Sets out this island\'s own places. Sounds with files stay, and one that fits a place moves there.">Island layout</button>');
// No file is dropped: a sound of the same kind (with files first) takes each place, empty ones that fit nowhere go, the rest is added
function layout(){
  const want=(g('island')|0)===3?yours.layout():LAYOUT[g('island')|0], used=new Set(), add=[];
  for(const [k,x,z,m={}] of want){
    const cat=m.cat??KIND[k][1], fit=items().filter(i=>!used.has(i)&&(at('cat',i)|0)===cat&&(at('loop',i)|0)===KIND[k][2]), i=fit.find(has)??fit[0];
    if(i===undefined){ add.push([k,x,z,m]); continue; }
    used.add(i); set('x',i,x); set('z',i,z); set('lift',i,m.lift??KIND[k][9]);
  }
  for(const i of items()) if(!used.has(i)&&!has(i)) set('on',i,0);
  for(const [k,x,z,m] of add) place(k,x,z,m);
}
document.getElementById('layout').onclick=()=>{ act(layout); choose(null); };
addEventListener('dragover',e=>e.preventDefault()); addEventListener('drop',e=>e.preventDefault());

const isles=document.getElementById('isles'), viewB=[...document.querySelectorAll('[data-view]')];
function scenery(i){ built=i; isle=i; use(i); CUR=BUILT[i]; BUILT.forEach((b,k)=>b.group.visible=k===i); fires=CUR.fires; ripples=[]; base0.visible=i<3; document.body.classList.toggle('picture',i===3);
  const T=ISLES[i]; [VIEWS.tower,VIEWS.dock]=T.views.map(v=>v[1]); viewB[1].textContent=T.views[0][0]; viewB[2].textContent=T.views[1][0];
  birds.forEach(b=>b.g.children.forEach(w=>w.material.color.set(T.bird)));
  [...isles.children].forEach((b,k)=>b.setAttribute('aria-pressed',k===i)); setHour(+hour.value); if(ui) ui.open(i===3); }
ISLES.forEach((T,i)=>{ const b=document.createElement('button'); b.textContent=T.name; b.onclick=()=>{ setG('island',i); scenery(i); panel(); }; isles.append(b); });
hour.oninput=()=>{ setG('hour',+hour.value); setHour(+hour.value); };

// ---- the picture island's controls
let ui=null;
const rayAt=e=>{ const r=canvas.getBoundingClientRect(); ptr.set((e.clientX-r.left)/r.width*2-1, 1-(e.clientY-r.top)/r.height*2); ray.setFromCamera(ptr,camera); return ray; };
ui=makeYoursUI({canvas, send, THREE, scene, ray:rayAt, hit:e=>{ const h=rayAt(e).intersectObjects([CUR.top,CUR.water])[0]; return h?h.point:null; }, target:()=>({x:cur.t.x+Math.random()*3-1.5, z:cur.t.z+Math.random()*3-1.5}),
  rebuild:()=>{ buildYours(); if(low){ const b=BUILT[3]; b.grass.full??=b.grass.count; b.grass.count=Math.round(b.grass.full/3); } if(isle===3) scenery(3); },
  editing:v=>{ if(v) choose(null); }}, yours);
J.addEventListener('scene',s=>ui.scene(s.json));
J.addEventListener('models',m=>ui.models(m));

// ---- from the plugin
J.addEventListener('help',h=>{ HELP=h; if(P) panel(); });
J.addEventListener('state',s=>{
  const first=!P;
  if(!dragging||first){ P=s.p; unsent(performance.now()); }
  V=s; document.body.classList.toggle('light',!!s.light);
  if(first||(sentYaw!==null&&Math.abs(((g('yaw')-sentYaw)%360+540)%360-180)>2)){ const az=g('yaw')*Math.PI/180; want.az=cur.az=az; sentYaw=Math.round(g('yaw')); }
  if(document.activeElement!==hour){ hour.value=g('hour'); setHour(g('hour')); }
  if((g('island')|0)!==built) scenery(g('island')|0);
  if(sel!==null&&at('on',sel)<.5) sel=null;
  for(const o of V.log) if(o.serial>seen){ const y=g('yaw')*Math.PI/180, r=o.dist*Math.sin(o.az), f=o.dist*Math.cos(o.az);
    let x=g('earx')+r*Math.cos(y)-f*Math.sin(y), z=g('earz')-r*Math.sin(y)-f*Math.cos(y); const k=Math.min(1,(rim(Math.atan2(z,x))-.4)/(Math.hypot(x,z)||1)); x*=k; z*=k;
    if(!first) ripples.push({x,z,y:floor(x,z)+(o.up?3:.6),at:performance.now(),c:HUE[at('cat',o.sound)|0]}); }
  seen=V.log.reduce((m,o)=>Math.max(m,o.serial),V.log.length?0:seen);
  if(first||(!dragging&&sig()!==shape&&!side.contains(document.activeElement&&document.activeElement.tagName==='SELECT'?document.activeElement:null))) panel(); else refresh();
});

function overlay(){
  if(!P) return;
  const now=performance.now(), alive=new Set(['ear']);
  const put=(b,x,y,z)=>{ const [sx,sy]=project(x,y,z); b.style.left=sx+'px'; b.style.top=sy+'px'; };
  const e=pin('ear'); if(!e.textContent) e.textContent='Listener'; put(e,g('earx'),floor(g('earx'),g('earz'))+.3,g('earz'));
  const all=items();
  document.getElementById('count').textContent=V.halted?'Press play in your DAW':`Sounds ${all.length} / ${N}`;
  for(const i of all){ alive.add(i); const b=pin(i), c=at('cat',i)|0; if(b.dataset.c!==String(c)){ b.dataset.c=c; b.innerHTML=sw(c)+CATS[c]; }
    put(b,at('x',i),floor(at('x',i),at('z',i))+at('lift',i),at('z',i)); b.classList.toggle('sel',i===sel); b.classList.toggle('quiet',!(heard(i).db>-60)||!(V.files[i]||[]).length);
    b.classList.toggle('fire',(V.flash[i]||0)>.5); }
  for(const [k,b] of els) if(!alive.has(k)){ b.remove(); els.delete(k); }
  document.getElementById('reach').setAttribute('d', sel!==null ? lineD(Array.from({length:65},(_,n)=>{ const a=n/64*6.283, x=at('x',sel)+Math.cos(a)*at('rng',sel), z=at('z',sel)+Math.sin(a)*at('rng',sel), k=Math.min(1,rim(Math.atan2(z,x))/(Math.hypot(x,z)||1)); return project(x*k,floor(x*k,z*k)+.15,z*k); }))+'Z' : '');
  ripples=ripples.filter(r=>now-r.at<1100);
  document.getElementById('dots').innerHTML=ripples.map(r=>{ const [a,b]=project(r.x,r.y,r.z), u=(now-r.at)/1100; return `<circle cx="${a}" cy="${b}" r="${3+u*18}" fill="none" stroke="${r.c}" stroke-width="2" opacity="${1-u}"/>`; }).join('')
    + V.dots.map(([x,z,l,s])=>{ const k=Math.min(1,(rim(Math.atan2(z,x))-.4)/(Math.hypot(x,z)||1)), [a,b]=project(x*k,floor(x*k,z*k)+.6,z*k); return `<circle cx="${a}" cy="${b}" r="${3+4*l}" fill="${HUE[at('cat',s)|0]}" opacity=".85"/>`; }).join('');
}
canvas.addEventListener('pointerup',e=>{ if(down&&Math.hypot(e.clientX-down[0],e.clientY-down[1])<=5&&sel!==null) choose(null); });
let down=null; canvas.addEventListener('pointerdown',e=>down=[e.clientX,e.clientY]);

// the camera is your head
let sentYaw=null;
function face(){ if(!P) return; let d=cur.az*180/Math.PI; d=((d+180)%360+360)%360-180; d=Math.round(d);
  if(d!==sentYaw){ sentYaw=d; setG('yaw',d); } }

size(); setHour(18.4); draw();
let last=0;
renderer.setAnimationLoop(now=>{ if(document.hidden||now-last<1000/30-2) return; const dt=Math.min(.1,(now-last)/1000); last=now; if(!still) t+=dt; draw(); face(); overlay(); });
window.__test={ cam(view){ document.querySelector(`[data-view=${view}]`).click(); cur.t.copy(want.t); cur.d=want.d; cur.el=want.el; cur.az=want.az; draw(); overlay(); }, choose };
send({t:'ready'});
