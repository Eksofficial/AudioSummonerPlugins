import * as THREE from "./three.module.min.js";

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
const topGeo = ringMesh(90, 220, (t,a)=>{ const r=t*rim(a), x=Math.cos(a)*r, z=Math.sin(a)*r; return new THREE.Vector3(x, ground(x,z)-.55*smooth(.94,1,t), z); },
  (v)=>{ const p=pondDist(v.x,v.z); let c=C(0x4f6330).lerp(C(0x8a8a46), fbm(v.x*.35,v.z*.35));
    c.lerp(C(0x7a6646), 1-smooth(.5,1.5,pathDist(v.x,v.z)+fbm(v.x*2,v.z*2)-.5));
    c.lerp(C(0x3b3428), 1-smooth(POND.r-.2,POND.r+.9,p)); return c; });
const top = new THREE.Mesh(topGeo, new THREE.MeshStandardMaterial({vertexColors:true, roughness:1, side:THREE.DoubleSide}));
top.receiveShadow = true; root.add(top);
const underGeo = ringMesh(40, 220, (t,a)=>{
  const base=rim(a), r=base*(1-Math.pow(t,1.5))*(1+(fbm(a*7,t*9)-.5)*.35*Math.sin(Math.PI*Math.min(1,t*1.6))) ;
  const x=Math.cos(a)*r, z=Math.sin(a)*r;
  const y = t===0 ? ground(Math.cos(a)*base, Math.sin(a)*base)-.55 : -.6 - t*13 - fbm(a*5,t*6)*2.4*t;
  return new THREE.Vector3(x,y,z);
}, (v,t)=> C(0x6b5844).lerp(C(0x2e2a30), Math.min(1,t*1.5)).lerp(C(0x8a735a), Math.max(0,fbm(v.y*1.4, v.x*.2)-.55)*1.6));
const under = new THREE.Mesh(underGeo, new THREE.MeshStandardMaterial({vertexColors:true, roughness:1, flatShading:true, side:THREE.DoubleSide}));
under.receiveShadow = true; root.add(under);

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
const grass = blades(42000); root.add(grass);

// ---- helpers for built things
const std = (color, extra={}) => new THREE.MeshStandardMaterial({color, roughness:.95, flatShading:true, ...extra});
function add(geo, mat, x,y,z, parent=root){ const m=new THREE.Mesh(geo,mat); m.position.set(x,y,z); m.castShadow=m.receiveShadow=true; parent.add(m); return m; }

// ---- the tower: laid stone by stone
const tower = new THREE.Group(); tower.position.set(-6.2, ground(-6.2,-5.8)-.3, -5.8); tower.rotation.y=.42; root.add(tower);
const W=2.7, TH=8.4;
add(new THREE.BoxGeometry(W-.14,TH,W-.14), std(0x3c3936), 0,TH/2,0, tower);
{
  const stones=[];
  for(let side=0;side<4;side++) for(let row=0;row<30;row++){
    let u=-W/2 + (row%2)*.16;
    while(u<W/2){ const w=Math.min(R(.28,.58), W/2-u); if(w>.08) stones.push({side,u:u+w/2,y:row*.28+.14,w:w-.035}); u+=w; }
  }
  for(let side=0;side<4;side++) for(let i=0;i<4;i++) stones.push({side,u:-W/2+.28+i*.71,y:TH+.28,w:.4,h:.55});
  const im=new THREE.InstancedMesh(new THREE.BoxGeometry(1,1,1), std(0xffffff), stones.length), d=new THREE.Object3D();
  stones.forEach((s,i)=>{ const a=s.side*Math.PI/2, out=W/2+R(-.04,.04);
    d.position.set(Math.sin(a)*out + Math.cos(a)*s.u, s.y, Math.cos(a)*out - Math.sin(a)*s.u); d.rotation.set(0,a,0); d.scale.set(s.w, s.h||.25, .18); d.updateMatrix(); im.setMatrixAt(i,d.matrix);
    im.setColorAt(i, C(0x77706a).lerp(C(0x4d4b47), rnd()).lerp(C(0x56603e), s.y<1.6 && rnd()<.4 ? .7 : 0));
  });
  im.castShadow=im.receiveShadow=true; tower.add(im);
}
const windowMat = new THREE.MeshBasicMaterial({color:0xffc56b});
for(const [x,y,z,ry] of [[0,6.2,W/2+.11,0],[0,4.3,W/2+.11,0],[W/2+.11,5.4,.2,Math.PI/2]]){
  const m=new THREE.Mesh(new THREE.PlaneGeometry(.3,.46), windowMat); m.position.set(x,y,z); m.rotation.y=ry; tower.add(m);
}
add(new THREE.BoxGeometry(.75,1.3,.1), std(0x3a2718), 0,.95,W/2+.1, tower);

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
// campfire
{
  const fx=-1.5, fz=-4.2, fy=ground(fx,fz);
  for(let i=0;i<6;i++){ const a=i/6*6.283, l=add(new THREE.CylinderGeometry(.09,.13,1.3,6), std(0x4a2e1a), fx+Math.cos(a)*.3, fy+.45, fz+Math.sin(a)*.3); l.rotation.set(Math.sin(a)*.65, 0, -Math.cos(a)*.65); }
  for(let i=0;i<11;i++){ const a=i/11*6.283; add(new THREE.DodecahedronGeometry(R(.17,.27)), std(0x6e6862), fx+Math.cos(a)*1.05, fy+.1, fz+Math.sin(a)*1.05); }
  fire(fx,fy+.25,fz,1.25,26,16,true);
}
// embers
const embers=new THREE.Points(new THREE.BufferGeometry(), new THREE.PointsMaterial({color:0xffb04a,size:.09,transparent:true,blending:THREE.AdditiveBlending,depthWrite:false}));
embers.geometry.setAttribute('position', new THREE.Float32BufferAttribute(new Float32Array(60*3),3)); embers.frustumCulled=false; scene.add(embers);

// ---- dock and torches
const wood = [0x6a5138,0x574330,0x7a5f40].map(c=>std(c));
for(let i=0;i<17;i++){ const z=2.3+i*.33, m=add(new THREE.BoxGeometry(R(1.7,1.95),.1,.27), wood[i%3], 2.0+i*.08, .02+R(-.015,.02), z); m.rotation.y=-.24+R(-.04,.04); }
for(let i=0;i<5;i++) for(const s of [-1,1]){ const z=2.6+i*1.25; add(new THREE.CylinderGeometry(.11,.13,1.6,7), wood[1], 2.08+i*.3+s*.98, -.28, z+s*.22); }
for(const [x,z] of [[.7,2.2],[3.6,2.0],[1.9,6.4],[4.9,7.4]]){
  const y=Math.max(ground(x,z),-.3);
  add(new THREE.CylinderGeometry(.06,.09,1.7,6), wood[1], x, y+.85, z);
  add(new THREE.CylinderGeometry(.14,.08,.22,7), std(0x2a1c12), x, y+1.75, z);
  fire(x,y+1.8,z,.48,5,7,false);
}
// lily pads and reeds
for(let i=0;i<22;i++){ const a=R(0,6.283), r=R(1.6,4); const x=POND.x+Math.cos(a)*r, z=POND.z+Math.sin(a)*r*.85; if(Math.abs(x-(2+(z-2.3)*.24))<1.3) continue; const m=add(new THREE.CircleGeometry(R(.18,.38),10,.4,5.6), std(0x4c6a35,{side:THREE.DoubleSide}), x,-.27,z); m.rotation.x=-Math.PI/2; m.rotation.z=R(0,6); m.castShadow=false; }
for(let i=0;i<260;i++){ const a=R(0,6.283), r=POND.r+R(-.6,.4); const x=POND.x+Math.cos(a)*r, z=POND.z+Math.sin(a)*r/1.15; if(z<3.6 && x<4) continue; const h=R(.5,1.3), m=add(new THREE.ConeGeometry(.03,h,4), std(0x8d8a4a), x, ground(x,z)+h/2-.05, z); m.rotation.z=R(-.2,.2); m.castShadow=false; }

// ---- water
const water = new THREE.Mesh(new THREE.CircleGeometry(POND.r+1.1, 80), new THREE.ShaderMaterial({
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
    }`}));
water.rotation.x=-Math.PI/2; water.position.set(POND.x,-.3,POND.z); root.add(water);

// ---- fence, trees, rocks
{
  let prev=null;
  for(let a=-.35;a<3.5;a+=.085){
    const r=rim(a)-.9, x=Math.cos(a)*r, z=Math.sin(a)*r, y=ground(x,z), h=R(.75,1);
    const m=add(new THREE.CylinderGeometry(.07,.09,h,6), wood[1], x,y+h/2-.05,z); m.rotation.set(R(-.1,.1),0,R(-.1,.1));
    if(prev && rnd()<.88){ for(const lift of [.35,.65]){ const A=new THREE.Vector3(prev.x,prev.y+lift,prev.z), B=new THREE.Vector3(x,y+lift,z); const rail=add(new THREE.BoxGeometry(.07,.07,A.distanceTo(B)), wood[0], 0,0,0); rail.position.copy(A).add(B).multiplyScalar(.5); rail.lookAt(B); } }
    prev={x,y,z};
  }
}
function pine(x,z,s){ const y=ground(x,z); add(new THREE.CylinderGeometry(.14*s,.22*s,1.2*s,6), std(0x3f2b1c), x,y+.5*s,z);
  for(let i=0;i<5;i++){ const m=add(new THREE.ConeGeometry((1.35-i*.2)*s, 1.25*s, 9, 1), std(C(0x233d2a).lerp(C(0x4a6236), i/6)), x, y+(1.35+i*.58)*s, z); m.rotation.y=R(0,6); } }
[[-11,-2,1.25],[-10,1.5,.9],[-12,3,.7],[3,-10,1.3],[5.2,-9,.9],[1,-12,.8],[10,-5,1.1],[11,-2.5,.75],[-2,-11,1]].forEach(p=>pine(...p));
for(let i=0;i<50;i++){ const a=R(0,6.283), r=Math.sqrt(rnd())*(rim(a)-.6), x=Math.cos(a)*r, z=Math.sin(a)*r; if(pondDist(x,z)<POND.r-.4) continue; const m=add(new THREE.DodecahedronGeometry(R(.12,.55)*(rnd()<.1?2:1)), std(C(0x6f6a63).multiplyScalar(R(.7,1.1))), x, ground(x,z), z); m.scale.y=R(.5,.8); m.rotation.set(R(0,6),R(0,6),0); }
// flowers
{ const n=600, im=new THREE.InstancedMesh(new THREE.IcosahedronGeometry(.055,0), std(0xffffff), n), d=new THREE.Object3D(); let k=0;
  while(k<n){ const cx=R(-12,12), cz=R(-10,12); for(let j=0;j<12&&k<n;j++){ const x=cx+R(-1,1), z=cz+R(-1,1); d.position.set(x, pondDist(x,z)<POND.r+.3||Math.hypot(x,z)>13.5 ? -40 : ground(x,z)+R(.2,.45), z); d.updateMatrix(); im.setMatrixAt(k,d.matrix); im.setColorAt(k, C(rnd()<.6?0xf1ead2:0xe4b94f)); k++; } }
  root.add(im); }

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

// ======== three islands: the first is built above; the other two here
const ISLES=[
 { name:'Old watch', pond:{x:3.5,z:5.5,r:4.6}, path:[[-4,-2.5],[-1,-.5],[.5,1.5],[1.8,3]], rise:{x:-5,z:-5,h:1.5}, shape:4, tint:0xffffff, grade:[1,1,1], bird:0x1d1b22, flies:true,
   views:[['Tower',{t:[-5,4.4,-5],d:52,el:.22,az:.15}],['Dock',{t:[2.4,.6,4.6],d:36,el:.46,az:-.12}]] },
 { name:'Harbour', pond:{x:2,z:7,r:6.6}, path:[[-7,-3],[-3,-1],[0,-1],[5,-3]], rise:{x:-8,z:-6,h:1.8}, shape:11, tint:0xd8f0ff, grade:[.97,1.02,1.03], bird:0xf4f2ea, flies:false,
   views:[['Lighthouse',{t:[-8,5,-6],d:56,el:.22,az:.3}],['Pier',{t:[1.5,.5,4],d:38,el:.42,az:-.35}]] },
 { name:'Frozen shrine', pond:{x:5,z:5,r:4.4}, path:[[-2,-1],[0,3],[-3,8],[-5,11]], rise:{x:-2,z:-6,h:2}, shape:23, tint:0xc4d8ff, grade:[.93,.99,1.09], bird:0x0f1018, flies:false,
   views:[['Shrine',{t:[-2,3,-5.5],d:46,el:.24,az:.1}],['Ice',{t:[4,.4,4],d:36,el:.5,az:-.2}]] } ];
function use(i){ const T=ISLES[i]; Object.assign(POND,T.pond); PATH.length=0; PATH.push(...T.path); Object.assign(RISE,T.rise); SHAPE=T.shape; }
function land_(topCol, underA, underB){
  const t_=new THREE.Mesh(ringMesh(90,220,(t,a)=>{ const r=t*rim(a), x=Math.cos(a)*r, z=Math.sin(a)*r; return new THREE.Vector3(x, ground(x,z)-.55*smooth(.94,1,t), z); }, topCol),
    new THREE.MeshStandardMaterial({vertexColors:true,roughness:1,side:THREE.DoubleSide})); t_.receiveShadow=true; root.add(t_);
  root.add(new THREE.Mesh(ringMesh(40,220,(t,a)=>{ const base=rim(a), r=base*(1-Math.pow(t,1.5))*(1+(fbm(a*7,t*9)-.5)*.35*Math.sin(Math.PI*Math.min(1,t*1.6))), x=Math.cos(a)*r, z=Math.sin(a)*r;
    return new THREE.Vector3(x, t===0 ? ground(Math.cos(a)*base,Math.sin(a)*base)-.55 : -.6-t*13-fbm(a*5,t*6)*2.4*t, z); }, (v,t)=>C(underA).lerp(C(underB),Math.min(1,t*1.5))),
    new THREE.MeshStandardMaterial({vertexColors:true,roughness:1,flatShading:true,side:THREE.DoubleSide})));
  return t_; }
const clearing=(x,z,list)=>list.some(([a,b,r])=>Math.hypot(x-a,z-b)<r);
function scatterRocks(n,col){ for(let i=0;i<n;i++){ const a=R(0,6.283), r=Math.sqrt(rnd())*(rim(a)-.6), x=Math.cos(a)*r, z=Math.sin(a)*r; if(pondDist(x,z)<POND.r-.4) continue; const m=add(new THREE.DodecahedronGeometry(R(.12,.5)), std(C(col).multiplyScalar(R(.75,1.1))), x, ground(x,z), z); m.scale.y=R(.5,.8); m.rotation.set(R(0,6),R(0,6),0); } }
function pier(x0,z0,n,dx){ for(let i=0;i<n;i++){ const z=z0+i*.34, m=add(new THREE.BoxGeometry(R(1.8,2.05),.1,.28), wood[i%3], x0+i*dx, .05+R(-.015,.02), z); m.rotation.y=-dx+R(-.04,.04); }
  for(let i=0;i<=n;i+=4) for(const s of [-1,1]) add(new THREE.CylinderGeometry(.12,.14,1.8,7), wood[1], x0+i*dx+s*1.02, -.3, z0+i*.34); }

// ---- harbour
function buildHarbour(){
  const topMesh=land_(v=>{ const p=pondDist(v.x,v.z); const c=C(0x6e7a44).lerp(C(0x9a9462),fbm(v.x*.35,v.z*.35));
      c.lerp(C(0xcdb482), 1-smooth(POND.r+.6,POND.r+3.4,p)); c.lerp(C(0x8d857a), 1-smooth(.6,1.6,pathDist(v.x,v.z))); c.lerp(C(0x5a5040), 1-smooth(POND.r-.6,POND.r+.2,p)); return c; }, 0x7d6c57, 0x2d2a33);
  const g=blades(16000,0x6f7d3e,0xc4ab62,(x,z)=>pondDist(x,z)<POND.r+2||clearing(x,z,[[-8,-6,3],[6,-6,2.6],[9,-2,2.2]])); root.add(g);
  const sea=new THREE.Mesh(new THREE.CircleGeometry(POND.r+1.1,90), water.material); sea.scale.setScalar(1); sea.rotation.x=-Math.PI/2; sea.position.set(POND.x,-.3,POND.z); sea.scale.set((POND.r+1.1)/5.7,(POND.r+1.1)/5.7,1); sea.geometry=new THREE.CircleGeometry(5.7,90); root.add(sea);
  // lighthouse
  const L=new THREE.Group(); L.position.set(-8,ground(-8,-6)-.2,-6); root.add(L);
  for(let i=0;i<6;i++){ const r0=1.55-i*.11; add(new THREE.CylinderGeometry(r0-.11,r0,1.25,18), std(i%2?0x9c3b30:0xe6dfcc,{flatShading:false}), 0,.62+i*1.25,0, L); }
  add(new THREE.CylinderGeometry(1.3,1.3,.18,18), std(0x2b2a2e), 0,7.6,0, L);
  add(new THREE.CylinderGeometry(.66,.66,1,10), windowMat, 0,8.2,0, L);
  add(new THREE.ConeGeometry(.98,.9,12), std(0x7c2f28), 0,9.15,0, L);
  for(let i=0;i<8;i++){ const a=i/8*6.283; add(new THREE.BoxGeometry(.07,1,.07), std(0x2b2a2e), Math.cos(a)*.72,8.2,Math.sin(a)*.72, L); }
  add(new THREE.BoxGeometry(.7,1.2,.12), std(0x3a2718), 0,.8,1.5, L);
  const beam=new THREE.Group(); beam.position.set(0,8.2,0); L.add(beam);
  const bm=new THREE.MeshBasicMaterial({color:0xffe2a8,transparent:true,opacity:.1,blending:THREE.AdditiveBlending,depthWrite:false,side:THREE.DoubleSide});
  const cone=new THREE.Mesh(new THREE.ConeGeometry(1.9,17,20,1,true), bm); cone.rotation.z=Math.PI/2; cone.position.x=8.5; beam.add(cone);
  // huts
  for(const [x,z,ry,roof] of [[6,-6,.3,0x6b3a2e],[9,-2,-.5,0x3d5560]]){ const h=new THREE.Group(); h.position.set(x,ground(x,z)-.1,z); h.rotation.y=ry; root.add(h);
    add(new THREE.BoxGeometry(2.6,1.6,2), std(0xb09a78), 0,.8,0,h); const r=add(new THREE.ConeGeometry(2.05,1.2,4), std(roof), 0,2.2,0,h); r.rotation.y=Math.PI/4; r.scale.z=.82;
    add(new THREE.BoxGeometry(.55,1,.08), std(0x3a2718), -.55,.5,1.02,h); add(new THREE.BoxGeometry(.5,.45,.06), windowMat, .55,.9,1.02,h); add(new THREE.BoxGeometry(.3,.8,.3), std(0x55504a), .7,2.5,-.3,h); }
  pier(.2,.2,22,.07);
  // boats
  const boats=[]; for(const [x,z,ry,sail] of [[-1.8,6.5,.5,true],[5.5,9,-.8,false]]){ const b=new THREE.Group(); b.position.set(x,-.12,z); b.rotation.y=ry; root.add(b);
    const hull=add(new THREE.SphereGeometry(1,12,8,0,6.283,Math.PI/2,Math.PI/2), std(0x6a3f28,{side:THREE.DoubleSide}), 0,.2,0,b); hull.scale.set(.72,.55,1.65);
    add(new THREE.BoxGeometry(1.2,.07,.28), wood[2], 0,.16,0,b); if(sail){ add(new THREE.CylinderGeometry(.05,.07,3,6), wood[1], 0,1.6,.2,b); const s=new THREE.Shape(); s.moveTo(0,0); s.lineTo(1.35,0); s.lineTo(0,2.4); add(new THREE.ShapeGeometry(s), std(0xe9e0c8,{side:THREE.DoubleSide}), .06,.65,.2,b).rotation.y=Math.PI/2; } boats.push(b); }
  // cargo
  for(let i=0;i<14;i++){ const x=R(-4.5,-2), z=R(-3.5,-1.5), y=ground(x,z); if(i%2) add(new THREE.BoxGeometry(.6,.6,.6), wood[i%3], x,y+.3,z).rotation.y=R(0,3); else add(new THREE.CylinderGeometry(.28,.28,.72,10), std(0x7a5230), x,y+.36,z); }
  for(const [x,z] of [[-1,.3],[1.4,.1],[1.2,6.8],[3.3,7]]){ const y=Math.max(ground(x,z),-.3); add(new THREE.CylinderGeometry(.06,.08,1.5,6), wood[1], x,y+.75,z); add(new THREE.BoxGeometry(.24,.3,.24), windowMat, x,y+1.6,z); fire(x,y+1.45,z,.26,4,6,false); }
  fire(7,ground(7,2)+.2,2,.8,18,12,true); for(let i=0;i<9;i++){ const a=i/9*6.283; add(new THREE.DodecahedronGeometry(.2), std(0x6e6862), 7+Math.cos(a)*.7, ground(7,2)+.08, 2+Math.sin(a)*.7); }
  scatterRocks(80,0x7a7470);
  return { top:topMesh, water:sea, grass:g, anim:t=>{ beam.rotation.y=t*.55; bm.opacity=.02+.13*night; boats.forEach((b,i)=>{ b.position.y=-.12+Math.sin(t*1.1+i*2)*.05; b.rotation.z=Math.sin(t*.8+i)*.05; }); } };
}

// ---- frozen shrine
function buildShrine(){
  const topMesh=land_(v=>{ const p=pondDist(v.x,v.z); const c=C(0xbcc8d8).lerp(C(0xeef2f8),fbm(v.x*.3,v.z*.3)); c.lerp(C(0x8c8f9a),1-smooth(.6,1.5,pathDist(v.x,v.z))); c.lerp(C(0x5d6a7c),1-smooth(POND.r-.2,POND.r+.6,p)); return c; }, 0x8d97a8, 0x24263a);
  const g=blades(3500,0x8a8468,0xbdb394,(x,z)=>clearing(x,z,[[-2,-6,5]])); root.add(g);
  const ice=new THREE.Mesh(new THREE.CircleGeometry(POND.r+.5,60), new THREE.MeshStandardMaterial({color:0x8fb9d8,roughness:.45,metalness:.1})); ice.rotation.x=-Math.PI/2; ice.position.set(POND.x,-.33,POND.z); ice.receiveShadow=true; root.add(ice);
  const stone=std(0x8a8c96), snow=std(0xeef3fa);
  const gy=(x,z)=>ground(x,z);
  for(let i=0;i<3;i++) add(new THREE.BoxGeometry(8.4-i*1.1,.35,5.6-i*.9), stone, -2, gy(-2,-6)+i*.35, -6);
  const base=gy(-2,-6)+1;
  for(const [dx,dz,h] of [[-2.7,1.3,4.6],[-.9,1.3,4.6],[.9,1.3,2.6],[2.7,1.3,1.4],[-2.7,-1.3,4.6],[-.9,-1.3,4.6],[.9,-1.3,3.5],[2.7,-1.3,4.6]]){ add(new THREE.CylinderGeometry(.27,.33,h,9), stone, -2+dx, base+h/2, -6+dz); add(new THREE.BoxGeometry(.8,.22,.8), h>4?stone:snow, -2+dx, base+h+.1, -6+dz); }
  add(new THREE.BoxGeometry(2.8,.4,3.4), stone, -3.8, base+4.95, -6); add(new THREE.BoxGeometry(2.9,.14,3.5), snow, -3.8, base+5.22, -6);
  const fallen=add(new THREE.CylinderGeometry(.3,.3,2.4,9), stone, 3.6, gy(3.6,-3)+.3, -3); fallen.rotation.set(0,.6,Math.PI/2);
  for(const x of [-4.6,.6]){ const y=gy(x,-2.4); add(new THREE.CylinderGeometry(.14,.22,1,7), stone, x,y+.5,-2.4); add(new THREE.CylinderGeometry(.46,.22,.3,9), std(0x3a3238), x,y+1.1,-2.4); fire(x,y+1.2,-2.4,.7,14,11,x<0); }
  for(let i=0;i<7;i++){ const a=i/7*6.283, x=-9+Math.cos(a)*2.4, z=4+Math.sin(a)*2.4, m=add(new THREE.BoxGeometry(.6,R(1.3,2.3),.35), std(0x6d7080), x, gy(x,z)+.7, z); m.rotation.set(R(-.12,.12),-a+1.57,R(-.12,.12)); }
  const cm=new THREE.MeshStandardMaterial({color:0x7fd8ff,emissive:0x2a86c8,emissiveIntensity:1.2,flatShading:true,roughness:.3});
  for(const [x,z] of [[-9,4],[8.5,-4],[10,3]]) for(let i=0;i<5;i++){ const h=R(.5,1.7), m=add(new THREE.ConeGeometry(h*.18,h,5), cm, x+R(-.5,.5), gy(x,z)+h*.4, z+R(-.5,.5)); m.rotation.set(R(-.4,.4),0,R(-.4,.4)); }
  const bark=std(0x2f2a30);
  for(const [x,z,s] of [[10,-1,1.2],[-11,-3,1.1],[6,-10,1],[-6,9,.8]]){ const y=gy(x,z); add(new THREE.CylinderGeometry(.1*s,.24*s,3*s,6), bark, x,y+1.5*s,z); for(let i=0;i<6;i++){ const l=R(.8,1.5)*s, b=new THREE.Group(); b.position.set(x,y+R(1.4,3)*s,z); b.rotation.set(0,R(0,6.28),R(.5,1.15)); root.add(b); add(new THREE.CylinderGeometry(.02*s,.07*s,l,5), bark, 0,l/2,0,b); } }
  for(const [x,z,s] of [[-10,-7,1.2],[-7,-11,.9],[8,-8,1.3],[11,-6,.8],[0,-12,1],[-12,2,.9]]){ const y=gy(x,z); add(new THREE.CylinderGeometry(.14*s,.22*s,1.2*s,6), bark, x,y+.5*s,z);
    for(let i=0;i<4;i++){ add(new THREE.ConeGeometry((1.35-i*.23)*s,1.25*s,9), std(0x2c4a4a), x,y+(1.3+i*.62)*s,z); add(new THREE.ConeGeometry((.98-i*.18)*s,.62*s,9), snow, x,y+(1.68+i*.62)*s,z); } }
  scatterRocks(60,0xaeb8c8);
  const n=1400, pos=new Float32Array(n*3), seeds=Array.from({length:n},()=>[R(-17,17),R(0,18),R(-17,17),R(0,6.28)]);
  const sg=new THREE.BufferGeometry(); sg.setAttribute('position',new THREE.BufferAttribute(pos,3));
  const flakes=new THREE.Points(sg,new THREE.PointsMaterial({map:dot('#fff','rgba(255,255,255,0)'),size:.17,transparent:true,depthWrite:false,opacity:.85})); flakes.frustumCulled=false; root.add(flakes);
  return { top:topMesh, water:ice, grass:g, anim:t=>{ seeds.forEach((s,i)=>{ pos[i*3]=s[0]+Math.sin(t*.6+s[3])*.8; pos[i*3+1]=18-((s[1]+t*.9)%18); pos[i*3+2]=s[2]+Math.cos(t*.5+s[3])*.8; }); sg.attributes.position.needsUpdate=true; } };
}
const BUILT=[{group:root, top, water, grass, fires, anim:()=>{}}];
for(const [i,fn] of [[1,buildHarbour],[2,buildShrine]]){ use(i); root=new THREE.Group(); root.visible=false; scene.add(root); fires=[]; const b=fn(); BUILT.push({group:root,fires,...b}); }
use(0); fires=BUILT[0].fires;
let CUR=BUILT[0], isle=0;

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
  [16.0, 0x6d9bd0, 0xd8d6c8, 0xfff0d0, 3.4, .85, 0xbdd4f0, 0x6a5a40, 1.3, [1.02,1.0,.96]],
  [18.4, 0x8d88b4, 0xe9b28c, 0xffb968, 3.6, .34, 0xc4b0cc, 0x5c4530, 1.0, [1.06,.99,.9]],
  [19.8, 0x353c68, 0xa5688a, 0xff7a58, 1.5, .14, 0x7d84b8, 0x35303a, 1.0, [1.02,.96,1.02]],
  [21.0, 0x111a34, 0x2c3b5c, 0x8fa8e0,  .9, .55, 0x50689a, 0x1c2030, .95, [.92,.98,1.1]],
  [23.0, 0x070b1a, 0x161f38, 0x7f98d8,  .7, .75, 0x3a5086, 0x10131f, .8,  [.88,.96,1.14]] ];
const grade=new THREE.Vector3(1,1,1); let night=0;
function setHour(h){
  let i=0; while(i<KEYS.length-2 && h>KEYS[i+1][0]) i++;
  const a=KEYS[i], b=KEYS[i+1], t=Math.min(1,Math.max(0,(h-a[0])/(b[0]-a[0])));
  const mc=k=>C(a[k]).lerp(C(b[k]),t), mn=k=>a[k]+(b[k]-a[k])*t;
  skyU.hi.value.copy(mc(1)); skyU.lo.value.copy(mc(2)); sun.color.copy(mc(3)); skyU.sunCol.value.copy(mc(3));
  sun.intensity=mn(4); const e=mn(5), az=-2.45; sun.position.set(Math.cos(az)*Math.cos(e), Math.sin(e), Math.sin(az)*Math.cos(e)).multiplyScalar(-1); sun.position.x*=-1; sun.position.z*=-1; sun.position.set(-Math.cos(e)*.9, Math.sin(e), -Math.cos(e)*.3).multiplyScalar(40);
  skyU.sunDir.value.copy(sun.position).normalize();
  hemi.color.copy(mc(6)); hemi.groundColor.copy(mc(7)); hemi.intensity=mn(8)*1.5;
  grade.set(...a[9].map((v,k)=>(v+(b[9][k]-v)*t)*ISLES[isle].grade[k]));
  const tint=C(ISLES[isle].tint); skyU.hi.value.multiply(tint); skyU.lo.value.multiply(tint); hemi.color.multiply(tint);
  scene.fog.color.copy(skyU.lo.value);
  night=smooth(19.2,21.2,h);
  water.material.uniforms.sky.value.copy(skyU.lo.value).lerp(skyU.hi.value,.4).multiplyScalar(1.15);
  water.material.uniforms.deep.value.set(0x123236).multiplyScalar(1-night*.65);
  clouds.forEach(c=>c.s.material.color.copy(skyU.lo.value).lerp(skyU.sunCol.value,.35).lerp(C(0xffffff),.45-night*.4).multiplyScalar(1.12-night*.4));
  stars.material.opacity=night; flies.material.opacity=ISLES[isle].flies?smooth(18.6,20.4,h):0;
  windowMat.color.set(0x5a4a38).lerp(C(0xffc56b), smooth(17.8,19.6,h)).multiplyScalar(1+night*.8);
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
  { const p=embers.geometry.attributes.position, f=fires.reduce((a,b)=>b.size>a.size?b:a); for(let i=0;i<p.count;i++){ const u=(t*.22+i/p.count*3.7)%1; p.setXYZ(i, f.x+Math.sin(i*7+t+u*5)*(.15+u*.8), f.y+u*4.6, f.z+Math.cos(i*3+t*.7+u*4)*(.15+u*.8)); } p.needsUpdate=true; }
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
  birds:['Birds',0,0,0,8,24,1,35,1,4.5], insects:['Insects',1,0,-6,20,16,1,35,2,.6], bell:['Bell',14,0,0,1,60,0,5,0,.8], own:['Other',8,0,0,10,16,1,35,0,.6] };
const LAYOUT=[ [['fire',-1.5,-4.2],['water',5.5,6],['wind',-6.2,-5.8],['birds',10,-5],['insects',-7,6]],
  [['water',3,8],['wind',-8,-6],['birds',5,4,{lift:7,rng:60}],['own',-1.8,6.5,{cat:9,at:0,den:14}],['bell',9,9],['own',7.5,-3,{cat:11,den:6,rng:14,lift:2}]],
  [['wind',-2,-6,{rng:120}],['fire',-4.6,-2.4,{lift:2}],['bell',-2,-6,{lift:6}],['own',10,6,{cat:3,den:2,rng:200,when:2}],['own',5,5,{cat:15,den:5,rng:12,lift:.5}]] ];

let P=null, V={dots:[],log:[],flash:[],bed:[],files:[],fired:0,mode:0}, sel=null, ripples=[], seen=0, built=-1, dragging=false, HELP={};
const g=k=>P[G[k]], at=(k,i)=>P[F[k]+i];
const setp=(i,v)=>{ P[i]=v; send({t:'set',i,v}); };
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
const awake=i=>{ const w=at('when',i)|0; return w===0||(w===2)===(g('hour')>20.2); };
function heard(i){ const b=bearing(at('x',i),at('z',i)), w=Math.max(0,Math.min(1,2*(1-b.d/at('rng',i)))), loop=at('loop',i)>.5;
  const gain=awake(i)&&at('lvl',i)>-48?w*(loop?1:4/(4+b.d)):0; return {d:b.d, side:sideName(b.a,b.d), db:gain>0?20*Math.log10(gain)+at('lvl',i):-Infinity}; }

// ---- panels
const UNIT={lvl:' dB',den:' /min',rng:' m',pit:' %',wid:' %',room:' %',air:' %',variation:' %',activity:' %',height:' %',level:' dB',ceiling:' dB'};
const shown=(k,v)=>k==='lvl'&&+v<=-48?'Off':Math.round(v*10)/10+UNIT[k];
const tip=k=>esc(HELP[k]||'');
const slider=(k,label,min,max,val,step=1)=>`<label for="c_${k}" title="${tip(k)}"><span>${label}</span><input type="range" id="c_${k}" min="${min}" max="${max}" step="${step}" value="${val}"><output>${shown(k,val)}</output></label>`;
const menu=(k,label,opts,val)=>`<label for="c_${k}" title="${tip(k)}"><span>${label}</span><select id="c_${k}">${opts.map((t,v)=>`<option value="${v}"${v===(val|0)?' selected':''}>${t}</option>`).join('')}</select></label>`;
function bind(k,index){ const e=side.querySelector('#c_'+k); if(!e) return;
  e.onpointerdown=()=>{ dragging=true; send({t:'begin',i:index}); }; e.onpointerup=e.onpointercancel=()=>{ dragging=false; send({t:'end',i:index}); };
  e[e.tagName==='SELECT'?'onchange':'oninput']=()=>{ setp(index,+e.value); if(e.nextElementSibling) e.nextElementSibling.value=shown(k,e.value); if(e.tagName==='SELECT') panel(); }; }
let shape='';
const sig=()=>sel===null?'place':[sel,at('cat',sel),at('loop',sel),(V.files[sel]||[]).join('|')].join(',');
function panel(){
  shape=sig();
  if(sel===null){
    side.innerHTML=`<h2>The place</h2>${menu('env','Environment',ENVS,g('env'))}${['room','air','variation','activity','height'].map(k=>slider(k,k[0].toUpperCase()+k.slice(1),0,k==='activity'?200:100,g(k))).join('')}
      <h2>Output <small id="mode"></small></h2>${slider('level','Level',-24,12,g('level'),.1)}${slider('ceiling','Ceiling',-12,0,g('ceiling'),.1)}
      <h2>Heard now</h2><div id="list"></div><h2>Last one-shots</h2><div id="log"></div>`;
    for(const k of ['env','room','air','variation','activity','height','level','ceiling']) bind(k,G[k]);
  } else {
    const i=sel, c=at('cat',i)|0, loop=at('loop',i)>.5, files=V.files[i]||[];
    side.innerHTML=`<div class="row"><h2>${sw(c)} ${CATS[c]}</h2><button id="back" aria-label="Close">×</button></div><p id="now"></p>
      ${menu('cat','Category',CATS,c)}${menu('loop','Plays as',['One-shots','Loop'],at('loop',i))}
      ${slider('lvl','Level',-48,6,at('lvl',i))}
      ${loop?slider('wid','Width',0,100,at('wid',i)):slider('den','Density',0,120,at('den',i))+slider('pit','Pitch',0,100,at('pit',i))+menu('at','Plays at',['The middle','Random in range'],at('at',i))}
      ${slider('rng','Range',3,250,at('rng',i))}${menu('when','When',['Day and night','Day only','Night only'],at('when',i))}
      <h2>Files</h2>${files.map(f=>`<div class="row"><span title="${esc(f)}">${esc(f)}</span></div>`).join('')||'<p>Nothing loaded, so this place is silent.</p>'}
      <button id="addf">Load files...</button><button id="tiles">Tiles and folder...</button><button id="clear">Clear files</button><button id="del">Remove this sound</button>`;
    for(const k of ['cat','lvl','den','pit','at','rng','when','wid']) bind(k,F[k]+i);
    // one-shots and loops keep their files differently: changing it empties the sound
    side.querySelector('#c_loop').onchange=e=>{ send({t:'clear',s:i}); set('loop',i,+e.target.value); panel(); };
    side.querySelector('#back').onclick=()=>choose(null);
    side.querySelector('#addf').onclick=()=>send({t:'load',s:i});
    side.querySelector('#tiles').onclick=()=>send({t:'sounds'});
    side.querySelector('#clear').onclick=()=>send({t:'clear',s:i});
    side.querySelector('#del').onclick=()=>{ send({t:'clear',s:i}); set('on',i,0); choose(null); };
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
  } else { const s=document.getElementById('now'); if(s){ const h=heard(sel); s.textContent=!awake(sel)?'Asleep at this hour.':h.db>-60?`At the listener: ${h.side}, ${Math.round(h.db)} dB, ${Math.round(h.d)} m away.`:`Out of earshot, ${Math.round(h.d)} m away.`; } }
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
function place(kind,x,z,more={}){ const i=Array.from({length:N},(_,n)=>n).find(n=>at('on',n)<.5); if(i===undefined) return null;
  const k=KIND[kind]; send({t:'clear',s:i});
  const v={cat:k[1],loop:k[2],lvl:k[3],den:k[4],rng:k[5],at:k[6],pit:k[7],when:k[8],lift:k[9],wid:100,x,z,...more,on:1};
  for(const f in v) set(f,i,v[f]); return i; }
const ghost=document.getElementById('ghost');
for(const k in KIND){ const b=document.createElement('button'); b.innerHTML=sw(KIND[k][1])+KIND[k][0]; shelf.append(b);
  let start=null, dragged=false;
  b.onpointerdown=e=>{ start=[e.clientX,e.clientY]; dragged=false; b.setPointerCapture(e.pointerId); };
  b.onpointermove=e=>{ if(!start||Math.hypot(e.clientX-start[0],e.clientY-start[1])<5) return; dragged=true; ghost.style.display='block'; ghost.textContent=KIND[k][0]; ghost.style.left=e.clientX+'px'; ghost.style.top=e.clientY+'px'; };
  b.onpointerup=e=>{ ghost.style.display='none'; start=null; if(dragged){ const p=land(e.clientX,e.clientY); if(p){ const i=place(k,p.x,p.z); if(i!==null) choose(i); } } };
  b.onclick=()=>{ if(!dragged){ const i=place(k,cur.t.x+Math.random()*4-2,cur.t.z+Math.random()*4-2); if(i!==null) choose(i); } };
}
shelf.insertAdjacentHTML('beforeend','<button id="layout" title="Sets out this island\'s own places. It clears the files of the sounds it replaces.">Island layout</button>');
document.getElementById('layout').onclick=()=>{ items().forEach(i=>{ send({t:'clear',s:i}); set('on',i,0); }); LAYOUT[g('island')|0].forEach(([k,x,z,m])=>place(k,x,z,m||{})); choose(null); };
addEventListener('dragover',e=>e.preventDefault()); addEventListener('drop',e=>e.preventDefault());

const isles=document.getElementById('isles'), viewB=[...document.querySelectorAll('[data-view]')];
function scenery(i){ built=i; isle=i; use(i); CUR=BUILT[i]; BUILT.forEach((b,k)=>b.group.visible=k===i); fires=CUR.fires; ripples=[];
  const T=ISLES[i]; [VIEWS.tower,VIEWS.dock]=T.views.map(v=>v[1]); viewB[1].textContent=T.views[0][0]; viewB[2].textContent=T.views[1][0];
  birds.forEach(b=>b.g.children.forEach(w=>w.material.color.set(T.bird)));
  [...isles.children].forEach((b,k)=>b.setAttribute('aria-pressed',k===i)); setHour(+hour.value); }
ISLES.forEach((T,i)=>{ const b=document.createElement('button'); b.textContent=T.name; b.onclick=()=>{ setG('island',i); scenery(i); panel(); }; isles.append(b); });
hour.oninput=()=>{ setG('hour',+hour.value); setHour(+hour.value); };

// ---- from the plugin
J.addEventListener('help',h=>{ HELP=h; if(P) panel(); });
J.addEventListener('state',s=>{
  const first=!P;
  if(!dragging||first) P=s.p;
  V=s; document.body.classList.toggle('light',!!s.light);
  if(first){ const az=g('yaw')*Math.PI/180; want.az=cur.az=az; }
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
