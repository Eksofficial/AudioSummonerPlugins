# Palisade's machine in Blender (bpy 5.x). python3 machine.py <outdir> [part ...]   Every moving part is a flat layer of its own; the camera is orthographic, so one picture serves every stake.
import bpy, math, sys, os, json
from mathutils import Vector, Matrix
OUT=sys.argv[1]; ONLY=sys.argv[2:]; os.makedirs(OUT,exist_ok=True)
PX=106; W,H=1290,1190; EL=math.radians(30); YAW=math.radians(13); CZ=2.75
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; col=sc.collection
PAL=dict(stone=(0x6a,0x62,0x86),stone2=(0x58,0x50,0x74),deck=(0x4a,0x43,0x63),groove=(0x1d,0x18,0x2b),bone=(0xf0,0xe4,0xc8),ink=(0x9c,0x3f,0x5e),wood=(0x9c,0x62,0x3e),wood2=(0x84,0x50,0x33),iron=(0x54,0x5a,0x70),dark=(0x38,0x3b,0x4e),verd=(0x4f,0xb8,0xa0),verd2=(0x3a,0x92,0x82),gold=(0xe2,0xb8,0x62),tip=(0xd9,0xdc,0xff),ember=(0xff,0x7a,0x3c),bronze=(0xd9,0x9a,0x4a),glass=(0xa9,0xe6,0xf2),water=(0x2f,0x6f,0xa8),foam=(0xbf,0xe4,0xf2),slab=(0x8f,0x88,0xa6),steel=(0xcf,0xd4,0xe6),woad=(0x4f,0x8f,0xd0),woad2=(0x3c,0x72,0xb4),madder=(0xb8,0x3f,0x52),plank=(0xa8,0x6e,0x48),plank2=(0x94,0x5e,0x3c),plt=(0x7c,0x86,0xa8),plt2=(0x92,0x9c,0xbc),dk1=(0x62,0x48,0x55),dk2=(0x6e,0x52,0x5e),sc1=(0x66,0x70,0x48),sc2=(0x55,0x5e,0x40),sc3=(0x78,0x80,0x50),rim1=(0x7d,0x5a,0x38),rim2=(0x92,0x6c,0x42),leath=(0x8a,0x34,0x46),hand=(0xe6,0xc9,0x9c),hall=(0x2c,0x24,0x3a),hall2=(0x35,0x2b,0x45),hide=(0xe9,0xd6,0xb0),oak=(0xa8,0x74,0x46),oak2=(0x96,0x64,0x3a),trt1=(0xb0,0x86,0x3e),trt2=(0x5c,0x7a,0x4a),trt3=(0x74,0x8e,0x50))
lin=lambda c:tuple(((q/255)/12.92 if q/255<=.04045 else ((q/255+.055)/1.055)**2.4) for q in c)+(1,)
MATS={}
def mat(n,flat=False):
    if n in MATS: return MATS[n]
    m=bpy.data.materials.new(n); m.use_nodes=True; t=m.node_tree; t.nodes.clear(); N=t.nodes.new; o=N('ShaderNodeOutputMaterial'); e=N('ShaderNodeEmission'); t.links.new(e.outputs[0],o.inputs[0]); c=lin(PAL[n])
    if flat: e.inputs[0].default_value=c; MATS[n]=m; return m
    g=N('ShaderNodeNewGeometry'); d=N('ShaderNodeVectorMath'); d.operation='DOT_PRODUCT'; L=(Matrix.Rotation(-YAW,3,'Z')@Vector((-.52,-.42,.86))).normalized(); d.inputs[1].default_value=L; t.links.new(g.outputs['Normal'],d.inputs[0])
    r=N('ShaderNodeValToRGB'); r.color_ramp.interpolation='CONSTANT'; E=r.color_ramp.elements; E[0].position=0; E[0].color=(.30,.28,.36,1); E[1].position=.18; E[1].color=(.50,.47,.56,1)
    for p,q in((.42,(.74,.72,.78,1)),(.70,(1,1,1,1)),(.93,(1.16,1.15,1.12,1))): x=E.new(p); x.color=q
    t.links.new(d.outputs['Value'],r.inputs[0])
    ao=N('ShaderNodeAmbientOcclusion'); ao.inputs['Distance'].default_value=.9; ao.samples=8
    mr=N('ShaderNodeMapRange'); mr.inputs[1].default_value=.25; mr.inputs[2].default_value=.95; mr.inputs[3].default_value=.55; mr.inputs[4].default_value=1; t.links.new(ao.outputs['AO'],mr.inputs[0])
    a=N('ShaderNodeVectorMath'); a.operation='MULTIPLY'; a.inputs[1].default_value=c[:3]; t.links.new(r.outputs[0],a.inputs[0]); b=N('ShaderNodeVectorMath'); b.operation='SCALE'; t.links.new(a.outputs[0],b.inputs[0]); t.links.new(mr.outputs[0],b.inputs['Scale']); t.links.new(b.outputs[0],e.inputs[0]); MATS[n]=m; return m
P={} # part name -> objects
def add(part,verts,faces,m,flat=False,smooth=False):
    me=bpy.data.meshes.new(part); me.from_pydata([tuple(v) for v in verts],[],faces); me.validate(); o=bpy.data.objects.new(part,me); col.objects.link(o); me.materials.append(mat(m,flat))
    import bmesh; b=bmesh.new(); b.from_mesh(me); bmesh.ops.recalc_face_normals(b,faces=b.faces); bmesh.ops.split_edges(b,edges=[e for e in b.edges if smooth and len(e.link_faces)==2 and e.calc_face_angle(0)>math.radians(32)]); b.to_mesh(me); b.free()
    if smooth:
        for f in me.polygons: f.use_smooth=len(f.vertices)==4
    P.setdefault(part,[]).append(o); return o
def ang(t): return math.sin(t),-math.cos(t) # 0 faces the viewer, + to the right
def wedge(part,r0,r1,a0,a1,z0,z1,m,n=None,smooth=True,yaw=0):
    n=n or max(2,int(abs(a1-a0)/math.radians(3))); full=abs(a1-a0)>6.28; v=[];f=[]; k=n if full else n+1
    for i in range(k):
        s,c=ang(a0+(a1-a0)*i/n+yaw); v+=[(r0*s,r0*c,z0),(r1*s,r1*c,z0),(r1*s,r1*c,z1),(r0*s,r0*c,z1)]
    for i in range(n):
        a=4*i;b=4*((i+1)%k)
        for q in range(4): f.append((a+q,b+q,b+(q+1)%4,a+(q+1)%4))
    if not full: f+=[(0,1,2,3),(4*n,4*n+1,4*n+2,4*n+3)]
    return add(part,v,f,m,smooth=smooth)
def disc(part,r,z0,z1,m,n=72,x=0,y=0,smooth=True):
    v=[];
    for z in(z0,z1): v+=[(x+r*math.cos(2*math.pi*i/n),y+r*math.sin(2*math.pi*i/n),z) for i in range(n)]
    f=[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)]+[tuple(range(n))[::-1],tuple(range(n,2*n))]; return add(part,v,f,m,smooth=smooth)
def lathe(part,prof,m,n=48,x=0,y=0,z=0,smooth=True):
    v=[];f=[]
    for r,h in prof: v+=[(x+r*math.cos(2*math.pi*(i+.5)/n),y+r*math.sin(2*math.pi*(i+.5)/n),z+h) for i in range(n)]
    for j in range(len(prof)-1): f+=[(j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i) for i in range(n)]
    f+=[tuple(range(n)),tuple(range((len(prof)-1)*n,len(prof)*n))]; return add(part,v,f,m,smooth=smooth)
RY=Matrix.Rotation(YAW,4,'Z')
def beam(part,a,b,w,h,m,yaw=True):
    a,b=Vector(a),Vector(b); d=(b-a).normalized(); s=d.cross(Vector((0,0,1)) if abs(d.z)<.95 else Vector((1,0,0))).normalized(); u=s.cross(d); v=[]
    for p in(a,b):
        for i,j in((-1,-1),(1,-1),(1,1),(-1,1)): v.append(p+s*i*w/2+u*j*h/2)
    if yaw: v=[RY@q for q in v]
    return add(part,v,[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],m)
def tube(part,pts,r,m,n=10,closed=False):
    v=[];f=[];K=len(pts); pts=[Vector(p) for p in pts]; up=None
    for i,p in enumerate(pts):
        d=(pts[(i+1)%K if closed else min(K-1,i+1)]-pts[i-1 if closed else max(0,i-1)]).normalized(); 
        s=d.cross(Vector((0,0,1)) if abs(d.z)<.9 else Vector((0,1,0))).normalized(); u=s.cross(d); v+=[p+s*r*math.cos(2*math.pi*q/n)+u*r*math.sin(2*math.pi*q/n) for q in range(n)]
    for i in range(K if closed else K-1):
        j=(i+1)%K; f+=[(i*n+q,i*n+(q+1)%n,j*n+(q+1)%n,j*n+q) for q in range(n)]
    if not closed: f+=[tuple(range(n)),tuple(range((K-1)*n,K*n))]
    return add(part,v,f,m,smooth=True)
def cyl(part,a,b,r,m,n=24,yaw=True):
    a,b=Vector(a),Vector(b)
    if yaw: a,b=RY@a,RY@b
    return tube(part,[a,b],r,m,n)
rad=math.radians
PAL.update(log=(0x7a,0x55,0x3c),log2=(0x68,0x47,0x36),log3=(0x8a,0x62,0x44),cut=(0xd2,0xa6,0x6c),moss=(0x7f,0xa8,0x4c),moss2=(0x5f,0x86,0x40),hide=(0xec,0xd8,0xb0),lace=(0xc8,0x9a,0x54),barrel=(0x9a,0x4a,0x3c),barrel2=(0x7e,0x3a,0x36),block=(0xb8,0x78,0x44),block2=(0x9a,0x60,0x38),bell=(0x8a,0x92,0xa8),bell2=(0xb0,0xb8,0xcc),cane=(0xc6,0xb8,0x5c),cane2=(0x9c,0x94,0x48),box=(0x6c,0x3e,0x34),steel=(0xc4,0xca,0xdc),glass=(0x4c,0xa0,0xa0),lit=(0xd8,0xff,0xc0),hand=(0xf6,0xd2,0xa0),felt=(0xb0,0x44,0x54),pebble=(0xa8,0xa2,0xb4),pebble2=(0x8a,0x84,0x9c),soil=(0x3a,0x30,0x3c),wick=(0xb0,0x84,0x50),wick2=(0x8c,0x64,0x3e))
import random; RN=random.Random(7); PI=math.pi
SX=[(i-3.5)*1.10 for i in range(8)]; BZ=1.95; BY=-.78   # where the stakes stand; the front board's top and face
def spin(part,o,M):
    for v in o.data.vertices: v.co=M@v.co
    return o
def pole(part,x,y,z0,z1,r,m,tip=.75,n=11):   # a log, cut to a point
    t=RN.random()*.6; o=lathe(part,[(r,0),(r,z1-z0-tip)],m,n,0,0,0,False); spin(part,o,Matrix.Translation((x,y,z0))@Matrix.Rotation(t,4,'Z'))
    o=lathe(part,[(r,0),(.03,tip)],'cut',n,0,0,0,False); spin(part,o,Matrix.Translation((x,y,z1-tip))@Matrix.Rotation(t,4,'Z'))
def box(part,x0,x1,y0,y1,z0,z1,m): return beam(part,((x0+x1)/2,y0,(z0+z1)/2),((x0+x1)/2,y1,(z0+z1)/2),abs(x1-x0),abs(z1-z0),m,False)
# ---- behind: the ground, the wall of sharpened logs and two rails that hold it
HX=4.75
box('base',-HX-.12,HX+.12,-1.05,2.05,-.02,.22,'soil'); box('base',-HX-.02,HX+.02,-.95,1.95,.2,.30,'dk1')
n=17
for i in range(n):
    x=-HX+.28+i*(2*HX-.56)/(n-1); u=abs(i-8)/8; pole('base',x,1.62+RN.uniform(-.04,.04),.25,5.0+.75*u*u+RN.uniform(-.16,.2),.285,('log','log2','log3')[(i*2+i//3)%3])
for z in(1.5,3.55): beam('base',(-HX+.05,1.28,z),(HX-.05,1.28,z),.2,.26,'wood2',False)
for i in range(0,n,4):
    x=-HX+.28+i*(2*HX-.56)/(n-1)
    for z in(1.5,3.55): beam('base',(x-.2,1.17,z-.2),(x+.2,1.17,z+.2),.05,.07,'lace',False); beam('base',(x+.2,1.17,z-.2),(x-.2,1.17,z+.2),.05,.07,'lace',False)
for x,z,r in((-3.9,.32,.34),(-1.3,.3,.26),(2.2,.32,.3),(4.2,.3,.3)): spin('base',lathe('base',[(r,0),(r*.9,.12),(r*.45,.2),(.02,.22)],'moss2',12,smooth=False),Matrix.Translation((x,1.02,z)))
# ---- in front: the board the stakes stand behind, the iron rail that joins them, two posts
nb=3
for k in range(nb):
    z0=.12+k*(BZ-.2)/nb; box('front',-HX+.05,HX-.05,BY-.10-.012*(k%2),BY+.08,z0+.015,z0+(BZ-.2)/nb-.015,('log','log3','log2')[k])
box('front',-HX,HX,BY-.18,BY+.16,BZ-.1,BZ,'iron')
for sx in(-1,1): beam('front',(sx*(HX-.02),BY-.02,.02),(sx*(HX-.02),BY-.02,BZ+.12),.34,.34,'wood',False); spin('front',lathe('front',[(.26,0),(.26,.1),(.02,.42)],'gold',4,smooth=False),Matrix.Translation((sx*(HX-.02),BY-.02,BZ+.12))@Matrix.Rotation(PI/4*0,4,'Z'))
for i in range(9): x=(i-4)*1.10; box('front',x-.05,x+.05,BY-.16,BY-.08,.2,BZ-.12,'iron') if abs(x)<4.3 else None
for i in range(8):   # a shield for the note's name
    pts=[(-.33,.26),(.33,.26),(.33,-.08),(0,-.34),(-.33,-.08)]; k=5; v=[(SX[i]+a,BY-.10,1.0+b) for a,b in pts]+[(SX[i]+a*.94,BY-.20,1.0+b*.94) for a,b in pts]; add('front',v,[tuple(range(k)),tuple(range(k,2*k))]+[(q,(q+1)%k,k+(q+1)%k,k+q) for q in range(k)],'dark')
for i in range(8): spin('front',lathe('front',[(.07,0),(.05,.05),(.01,.07)],'gold',8),Matrix.Translation((SX[i],BY,BZ)))
# ---- a stake: its head's top is at 0, the post runs down out of sight. Six materials, six sizes
NS=6; RAD=[.36+.044*k for k in range(NS)]; AX=(0,.60,.10); AL=.62
def stake(m,k):
    p=f'st{m}_{k}'; R=RAD[k]; lt=lambda prof,mm,n=30,x=0,y=0,z=0,sm=True: lathe(p,prof,mm,n,x,y,z,sm)
    lt([(.15,-5.2),(.15,-.3)],'log3' if m in(2,5) else 'log',9,sm=False)
    beam(p,(0,.10,-.62),(0,.62,-.2),.10,.10,'iron',False); beam(p,(0,.60,-.28),(0,.60,.10),.10,.10,'iron',False)
    if m==0:
        h=1.02+R*.9; lt([(R*.62,-h),(R*1.0,-h*.5),(R*.93,-.10)],'barrel'); lt([(R*.99,-h*.55),(R*1.02,-h*.5),(R*.99,-h*.45)],'gold'); lt([(R*.66,-h-.05),(R*.68,-h+.06)],'iron')
        lt([(R*.98,-.17),(R*1.01,-.15),(R*1.01,-.05),(R*.97,-.03)],'lace'); lt([(R*.97,-.07),(R*.96,-.015),(R*.6,.0),(.02,.0)],'hide'); 
        for q in range(12): a=2*PI*q/12; b=a+PI/12; tube(p,[(R*1.0*math.cos(a),R*1.0*math.sin(a),-.12),(R*1.01*math.cos(b),R*1.01*math.sin(b),-h*.46)],.018,'lace',5); tube(p,[(R*1.01*math.cos(b),R*1.01*math.sin(b),-h*.46),(R*math.cos(a+PI/6),R*math.sin(a+PI/6),-.12)],.018,'lace',5)
        o=lathe(p,[(R*.36,-.02),(R*.34,.006),(.02,.007)],'barrel2',24)
    if m==1:
        r=R*.72; L=R*1.12; o=lathe(p,[(r,-L),(r*1.03,-L*.6),(r*1.03,L*.6),(r,L)],'block',14,smooth=False); spin(p,o,Matrix.Translation((0,0,-r))@Matrix.Rotation(PI/2,4,'Y'))
        for sx in(-1,1):
            spin(p,lathe(p,[(r*1.09,-.05),(r*1.09,.05)],'iron',14,smooth=False),Matrix.Translation((sx*L*.72,0,-r))@Matrix.Rotation(PI/2,4,'Y')); spin(p,lathe(p,[(r*.86,0),(r*.84,.02)],'cut',14),Matrix.Translation((sx*L,0,-r))@Matrix.Rotation(sx*PI/2,4,'Y')); spin(p,lathe(p,[(r*.4,0),(r*.38,.035)],'block2',12),Matrix.Translation((sx*L,0,-r))@Matrix.Rotation(sx*PI/2,4,'Y'))
        box(p,-L*.52,L*.52,-.16*R-r*.12,.0-r*.12,-.05,.035,'groove'); box(p,-.045,.045,-.34*R,.16*R,-.05,.036,'groove'); lt([(.2,-2*r-.12),(.26,-2*r+.1)],'iron',10)
    if m==2:
        h=1.25*R+.35; lt([(R*1.02,-h),(R*1.06,-h+.07),(R*.86,-h+.2),(R*.72,-h*.45),(R*.60,-.14),(R*.34,-.02),(.02,.0)],'bell',36); lt([(R*1.04,-h-.02),(R*1.09,-h+.03),(R*1.04,-h+.09)],'bell2',36); lt([(R*.77,-h*.52),(R*.80,-h*.49),(R*.755,-h*.42)],'gold',36); lt([(R*.52,-.105),(R*.54,-.09),(R*.44,-.05)],'gold',30); lt([(R*.9,-h-.03),(.1,-h+.0)],'groove',30); lt([(.09,-h-.32),(.13,-h-.25),(.09,-h-.18)],'gold',12)
    if m==3:
        for a,dz,f in((-PI/2,.0,1),(PI*.17,-.13,.9),(PI*.83,-.26,.86)):
            r=R*.47*f; x,y=R*.53*math.cos(a),R*.53*math.sin(a); h=1.05+R*.9; o=lt([(r,-h),(r*1.0,-h*.52),(r*1.12,-h*.5),(r,-h*.47),(r,-h*.09),(r*1.08,-h*.05),(r*1.0,dz)],'cane',16,x,y,dz*.0); lathe(p,[(r*.74,dz-.02),(r*.72,dz+.006)],'groove',16,x,y)
            lathe(p,[(r*1.13,-h*.52),(r*1.16,-h*.5),(r*1.13,-h*.48)],'cane2',16,x,y)
        lt([(R*1.04,-.62),(R*1.06,-.58),(R*1.06,-.46),(R*1.04,-.42)],'lace',24); lt([(R*1.0,-1.22),(R*1.02,-1.12)],'lace',24)
    if m==4:
        w=R*1.02; d=R*.86; box(p,-w,w,-d,d*.9,-.52,-.12,'box'); box(p,-w*1.04,w*1.04,-d*1.05,d*.95,-.15,-.08,'block'); spin(p,lathe(p,[(R*.26,0),(R*.25,.012)],'groove',18),Matrix.Translation((0,-d*.1,-.08)))
        box(p,-w*.92,w*.92,d*.30,d*.42,-.10,.04,'iron'); tube(p,[(-w*.95,d*.36,.05),(w*.95,d*.36,.05)],.03,'gold',8)
        for q in range(5): x=(q-2)*w*.38; l=d*(1.32-.17*abs(q-1.4)); g=[Vector((x,d*.75,-.02)),Vector((x,d*.36,.05)),Vector((x,d*.36-l*.55,.045)),Vector((x,d*.36-l,.02))]; [beam(p,g[j],g[j+1],w*.26,.028,'steel',False) for j in range(3)]; beam(p,g[3],g[3]+Vector((0,-.05,.0)),w*.28,.04,'bell2',False)
        for sx in(-1,1): box(p,sx*w-.03,sx*w+.03,-d*1.03,-d*1.03+.08,-.5,-.12,'gold')
    if m==5:
        lt([(R*.98,-.95),(R*1.02,-.9),(R*1.02,-.68),(R*.92,-.62)],'iron',8,sm=False); lt([(R*.80,-.66),(R*.86,-.4),(R*.80,-.16),(R*.55,-.03),(.02,.0)],'glass',28); lt([(R*.88,-.42),(R*.91,-.39),(R*.88,-.35)],'gold',28)
        g=[(R*.36*math.cos(q*.7),R*.36*math.sin(q*.7),0) for q in range(1)]
        for q in range(4): a=PI/2*q+PI/4; tube(p,[(R*.95*math.cos(a),R*.95*math.sin(a),-.65),(R*.92*math.cos(a),R*.92*math.sin(a),-.36),(R*.62*math.cos(a),R*.62*math.sin(a),-.03)],.032,'iron',7)
        z=-.50; pts=[]
        for q in range(9): u=q/8; pts.append((R*.80*(u*2-1)*.72,-R*.87+.05*abs(u*2-1)*4*R*.5,z+.10*(0 if q%2==0 else (1 if q%4==1 else -1))+.12))
        mat('lit',True); tube(p,pts,.045,'lit',6); lt([(.2,-1.22),(.24,-1.0),(R*.6,-.94)],'dark',8,sm=False)
        for q in range(8): a=PI/4*q+PI/8; spin(p,lathe(p,[(.03,0),(.02,.04)],'gold',7),Matrix.Translation((R*1.0*math.cos(a),R*1.0*math.sin(a),-.79))@Matrix.Rotation(a,4,'Z')@Matrix.Rotation(PI/2,4,'Y'))
# ---- what strikes it, hinged behind the head. Angle 0 lies on it
NA=6
def striker(b,u):
    p='arm'; q=math.radians(4+78*u); O=Vector(AX); d=Vector((0,-math.cos(q),math.sin(q))); up=Vector((0,math.sin(q),math.cos(q))); T=lambda a,x,z:O+d*a+Vector((x,0,0))+up*z
    tube(p,[O+Vector((-.13,0,0)),O+Vector((.13,0,0))],.085,'gold',12)
    def bx(a0,a1,x0,x1,z0,z1,m,t=1): add(p,[T(a0,x0,z0),T(a0,x1,z0),T(a0,x1,z1),T(a0,x0,z1),T(a1,x0*t,z0*t),T(a1,x1*t,z0*t),T(a1,x1*t,z1*t),T(a1,x0*t,z1*t)],[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],m)
    if b==0:
        bx(0,.34,-.06,.06,-.04,.07,'wood'); bx(.26,.44,-.12,.12,-.05,.10,'box'); bx(.40,.70,-.18,.18,-.05,.07,'hand')
        for x,l in((-.135,.22),(-.045,.29),(.045,.28),(.135,.20)): bx(.70,.70+l,x-.040,x+.040,-.045,.05,'hand')
        add(p,[T(.44,.16,-.04),T(.58,.16,-.04),T(.72,.33,-.05),T(.62,.35,-.05),T(.44,.16,.06),T(.58,.16,.06),T(.72,.33,.04),T(.62,.35,.04)],[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],'hand')
    else:
        tube(p,[T(0,0,.02),T(.80 if b==1 else .62,0,.02)],.045 if b==1 else .04,'bone' if b==1 else 'wood',8); bx(.02,.20,-.075,.075,-.05,.09,'box')
        if b==1: o=lathe(p,[(.02,-.11),(.075,-.05),(.085,.03),(.03,.11)],'bone',12); [setattr(v,'co',T(.82+v.co.z,v.co.x,v.co.y+.02)) for v in o.data.vertices]
        else: o=lathe(p,[(.03,-.16),(.15,-.12),(.185,0),(.15,.12),(.03,.16)],'felt',16); [setattr(v,'co',T(.66+v.co.x,v.co.z,v.co.y+.05)) for v in o.data.vertices]
# ---- a stone, and the basket they lie in
def rock(p,C,r,seed,rot,m):
    import bmesh; g=random.Random(seed); b=bmesh.new(); bmesh.ops.create_icosphere(b,subdivisions=2,radius=1); M=Matrix.Rotation(rot,3,'X')@Matrix.Rotation(rot*.6+seed,3,'Y'); D=[Vector((g.uniform(-1,1),g.uniform(-1,1),g.uniform(-1,1))).normalized() for _ in range(9)]
    v=[]
    for q in b.verts: c=q.co.copy(); k=min([1]+[ (.80+.02*j)/max(.01,c.dot(d)) for j,d in enumerate(D)]); c=c*min(1,k); c.z*=.86; v.append(Vector(C)+(M@c)*r)
    f=[tuple(x.index for x in q.verts) for q in b.faces]; b.free(); return add(p,v,f,m)
KX,KY=-2.75,-2.0
o=[lathe('basket',[(.42,.0),(.56,.32),(.60,.52)],'wick',20,KX,KY,0,False),lathe('basket',[(.61,.50),(.65,.54),(.61,.60)],'wick2',20,KX,KY),lathe('basket',[(.545,.22),(.57,.25),(.565,.29)],'wick2',20,KX,KY),lathe('basket',[(.56,.55),(.1,.57)],'groove',20,KX,KY)]
for j,(x,y,z) in enumerate(((-.3,.12,.62),(.05,.26,.66),(.33,.06,.62),(-.12,-.22,.62),(.2,-.26,.64),(.02,.0,.82))): rock('basket',(KX+x,KY+y,z),.225,j+3,j*1.3,'pebble' if j%2 else 'pebble2')
# ---- render set-up
rad=math.radians
r=sc.render; r.engine='CYCLES'; sc.cycles.device='CPU'; sc.cycles.samples=int(os.environ.get('SPP','20')); sc.cycles.use_denoising=False; sc.cycles.max_bounces=0; r.film_transparent=True; r.resolution_x,r.resolution_y=W,H; r.image_settings.file_format='PNG'; r.image_settings.color_mode='RGBA'; sc.view_settings.view_transform='Standard'; r.threads_mode='FIXED'; r.threads=int(os.environ.get('THR','4'))
cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=W/PX; co=bpy.data.objects.new('c',cam); col.objects.link(co); sc.camera=co
CR=Vector((math.cos(YAW),-math.sin(YAW),0)); FH=Vector((math.sin(YAW),math.cos(YAW),0)); U=FH*math.sin(EL)+Vector((0,0,math.cos(EL))); F=FH*math.cos(EL)-Vector((0,0,math.sin(EL))); ctr=U*CZ; co.location=ctr-F*40; co.rotation_euler=(math.pi/2-EL,0,-YAW); cam.clip_end=100
r.use_freestyle=True; vl=sc.view_layers[0]; vl.use_freestyle=True; fsx=vl.freestyle_settings; fsx.crease_angle=rad(150)
ls=fsx.linesets.new('l') if not fsx.linesets else fsx.linesets[0]; ls.select_silhouette=True; ls.select_border=True; ls.select_crease=True; ls.linestyle=bpy.data.linestyles.new('s') if not ls.linestyle else ls.linestyle; ls.linestyle.thickness=3.0; ls.linestyle.color=(.006,.004,.012); ls.linestyle.alpha=.96; r.line_thickness_mode='ABSOLUTE'
def shot(name,parts,hold=()):
    if ONLY and not any(name.startswith(q) for q in ONLY): return
    allo=[o for os_ in P.values() for o in os_]; on=[o for p in parts for o in P[p]]; ho=[o for p in hold for o in P[p]]
    for o in allo: o.hide_render=not(o in on or o in ho); o.is_holdout=o in ho
    r.filepath=f'{OUT}/{name}.png'
    # draw only the part's own box
    pts=[]; vo=[o for o in on]; 
    for o in vo: pts+=[o.matrix_world@v.co for v in o.data.vertices]
    xs=[W/2+p.dot(CR)*PX for p in pts]; ys=[H/2-(p.dot(U)-CZ)*PX for p in pts]; b=[max(0,min(xs)-8),max(0,min(ys)-8),min(W,max(xs)+8),min(H,max(ys)+8)]
    r.use_border=True; r.use_crop_to_border=False; r.border_min_x,r.border_max_x=b[0]/W,b[2]/W; r.border_min_y,r.border_max_y=1-b[3]/H,1-b[1]/H
    bpy.ops.render.render(write_still=True)
    if hold: # ink lines ignore hold-outs, so trim them with a second pass that has no lines
        from PIL import Image,ImageFilter,ImageChops
        r.use_freestyle=False; q=sc.cycles.samples; sc.cycles.samples=6; r.filepath=OUT+f'/_m{os.getpid()}.png'; bpy.ops.render.render(write_still=True); r.use_freestyle=True; sc.cycles.samples=q
        m=Image.open(r.filepath).getchannel('A').filter(ImageFilter.MaxFilter(3)); os.remove(r.filepath); f=f'{OUT}/{name}.png'; i=Image.open(f); i.putalpha(ImageChops.multiply(i.getchannel('A'),m)); i.save(f)

def clear(part):
    for o in P.pop(part,[]): bpy.data.objects.remove(o)
if __name__=='__main__':
    json.dump(dict(px=PX,w=W,h=H,cz=CZ,sx=SX,bz=BZ,by=BY,ns=NS,na=NA,rad=RAD,kx=KX,ky=KY),open(OUT+'/geo.json','w'))
    if ONLY and ONLY[0]=='all':   # one picture of everything, to look at
        ONLY=[]; names=[]; hs=[3.0,3.3,3.55,3.7,4.1,4.05,4.4,4.8]; ks=[5,4,3,3,2,2,1,0]; ms=[0,0,0,3,4,2,1,5]
        for i in range(8):
            stake(ms[i],ks[i]); n_=f'st{ms[i]}_{ks[i]}'; P[f'x{i}']=P.pop(n_); names.append(f'x{i}'); striker(i%3,0 if i==2 else 1); P[f'y{i}']=P.pop('arm'); names.append(f'y{i}')
            for q in(f'x{i}',f'y{i}'):
                for o in P[q]: o.matrix_world=Matrix.Translation((SX[i],0,hs[i]))
        rock('stone',(SX[2]+.5,0,5.2),.22,1,.4,'pebble'); shot('all',['base','front','basket','stone']+names); sys.exit()
    for k in('base','front','basket'): shot(k,[k])
    for m in range(6):
        for k in range(NS): stake(m,k); shot(f'st{m}_{k}',[f'st{m}_{k}'])
    for b in range(3):
        for f_ in range(NA): clear('arm'); striker(b,f_/(NA-1)); shot(f'arm{b}_{f_}',['arm'])
    for j in range(6): clear('stone'); rock('stone',(0,0,0),.23,1,j*PI/3,'pebble'); shot(f'stone_{j}',['stone'])
