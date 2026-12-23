# Caltrop's machine in Blender (bpy 5.x). python3 -I machine.py <outdir> [part ...]   Renders every moving part as its own flat layer.
import bpy, math, sys, os, json
from mathutils import Vector, Matrix
OUT=sys.argv[1]; ONLY=sys.argv[2:]; os.makedirs(OUT,exist_ok=True)
PX=106; W,H=1200,1190; EL=math.radians(30); YAW=math.radians(13); CZ=2.80  # pixels per unit at 2x; centre height on screen
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; col=sc.collection
PAL=dict(stone=(0x6a,0x62,0x86),stone2=(0x58,0x50,0x74),deck=(0x4a,0x43,0x63),groove=(0x1d,0x18,0x2b),bone=(0xf0,0xe4,0xc8),ink=(0x9c,0x3f,0x5e),wood=(0x9c,0x62,0x3e),wood2=(0x84,0x50,0x33),iron=(0x54,0x5a,0x70),dark=(0x38,0x3b,0x4e),verd=(0x4f,0xb8,0xa0),verd2=(0x3a,0x92,0x82),gold=(0xe2,0xb8,0x62),tip=(0xd9,0xdc,0xff),ember=(0xff,0x7a,0x3c),bronze=(0xd9,0x9a,0x4a),glass=(0xa9,0xe6,0xf2),water=(0x2f,0x6f,0xa8),foam=(0xbf,0xe4,0xf2),slab=(0x8f,0x88,0xa6),steel=(0xcf,0xd4,0xe6),woad=(0x4f,0x8f,0xd0),woad2=(0x3c,0x72,0xb4),madder=(0xb8,0x3f,0x52),plank=(0xa8,0x6e,0x48),plank2=(0x94,0x5e,0x3c),plt=(0x7c,0x86,0xa8),plt2=(0x92,0x9c,0xbc),dk1=(0x62,0x48,0x55),dk2=(0x6e,0x52,0x5e))
lin=lambda c:tuple(((q/255)/12.92 if q/255<=.04045 else ((q/255+.055)/1.055)**2.4) for q in c)+(1,)
MATS={}
def mat(n,flat=False):
    if n in MATS: return MATS[n]
    m=bpy.data.materials.new(n); m.use_nodes=True; t=m.node_tree; t.nodes.clear(); N=t.nodes.new; o=N('ShaderNodeOutputMaterial'); e=N('ShaderNodeEmission'); t.links.new(e.outputs[0],o.inputs[0]); c=lin(PAL[n])
    if flat: e.inputs[0].default_value=c; MATS[n]=m; return m
    g=N('ShaderNodeNewGeometry'); d=N('ShaderNodeVectorMath'); d.operation='DOT_PRODUCT'; L=Vector((-.52,-.42,.86)).normalized(); d.inputs[1].default_value=L; t.links.new(g.outputs['Normal'],d.inputs[0])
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
# ---- the platform: a stone footing and an eight-sided timber deck
DECK=1.6; SF=3.12; OCT=math.pi/8
def octo(part,r0,r1,z0,z1,m,k=None): # one or all of the eight straight sides
    for i in range(8) if k is None else k:
        a0,a1=i*math.pi/4-OCT,i*math.pi/4+OCT; v=[]
        for a in(a0,a1):
            s,c=ang(a); v+=[(r0*s,r0*c,z0),(r1*s,r1*c,z0),(r1*s,r1*c,z1),(r0*s,r0*c,z1)]
        add(part,v,[(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(0,1,2,3),(4,5,6,7)],m)
for i in range(8):
    for j in range(3):
        a0,a1=i*math.pi/4-OCT,i*math.pi/4+OCT; p,q=Vector(ang(a0)+(0,)),Vector(ang(a1)+(0,)); u,w=p.lerp(q,j/3+.012),p.lerp(q,(j+1)/3-.012); v=[]
        for d in(u,w): v+=[d*4.3+Vector((0,0,0)),d*5.0+Vector((0,0,0)),d*5.0+Vector((0,0,.62)),d*4.3+Vector((0,0,.62))]
        add('base',v,[(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(0,1,2,3),(4,5,6,7)],'stone' if (i*3+j)%4 else 'stone2')
octo('base',0,4.92,.02,.8,'groove')
for i in range(8): # upright boards round the side
    a0,a1=i*math.pi/4-OCT,i*math.pi/4+OCT; p,q=Vector(ang(a0)+(0,)),Vector(ang(a1)+(0,)); n=7
    for j in range(n):
        u,w=p.lerp(q,j/n+.008),p.lerp(q,(j+1)/n-.008); h=DECK-.12; v=[]
        for d in(u,w): v+=[d*4.6+Vector((0,0,.66)),d*5.04+Vector((0,0,.66)),d*5.04+Vector((0,0,h)),d*4.6+Vector((0,0,h))]
        add('base',v,[(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(0,1,2,3),(4,5,6,7)],'plank' if (i*2+j)%3 else 'plank2')
octo('base',4.72,5.14,DECK-.14,DECK+.06,'iron')
for i in range(8):
    s,c=ang(i*math.pi/4+OCT); tube('base',[(5.02*s,5.02*c,.6),(5.02*s,5.02*c,DECK+.1)],.13,'iron',8); lathe('base',[(.17,0),(.17,.1),(.02,.2)],'gold',10,x=5.0*s,y=5.0*c,z=DECK+.08)
for j in range(16): # deck planks, clipped to the eight sides
    x0,x1=-4.75+j*.594,-4.75+(j+1)*.594-.03; R=4.74*math.cos(OCT); 
    def yl(x): x=abs(x); return min(R,R*math.sqrt(2)-x)
    a,b=yl(x0),yl(x1); 
    if min(a,b)<=.05: continue
    v=[RY@Vector(q) for q in((x0,-a,DECK),(x1,-b,DECK),(x1,b,DECK),(x0,a,DECK))] if 0 else [Vector(q) for q in((x0,-a,DECK),(x1,-b,DECK),(x1,b,DECK),(x0,a,DECK))]
    add('base',v+[q-Vector((0,0,.1)) for q in v],[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],'dk1' if j%3 else 'dk2')
octo('base',3.02,3.12,DECK,DECK+.12,'iron'); octo('base',3.74,3.84,DECK,DECK+.12,'iron'); octo('base',3.12,3.74,DECK,DECK+.03,'groove') # the trough of coals
for i in range(9): # palisade at the back
    a=rad(112+17*i); s,c=ang(a); h=1.15+.32*((i*5)%3)/2; lathe('base',[(.36,0),(.36,h),(.03,h+.52)],'plank' if i%2 else 'plank2',7,x=4.42*s,y=4.42*c,z=DECK,smooth=False)
for i in range(8): a,b=rad(112+17*i),rad(129+17*i); s,c=ang(a); s2,c2=ang(b); tube('base',[(4.06*s,4.06*c,DECK+.72),(4.06*s2,4.06*c2,DECK+.72)],.07,'bone',8)
# ---- what is struck: its top is at SF, and the outer ring is where the sticks land
R1=2.15
def stand(p): lathe(p,[(1.5,0),(1.5,.14),(.62,.2),(.5,.5),(.5,.95),(.95,1.22)],'iron',40,z=DECK); lathe(p,[(.60,.42),(.60,.58)],'gold',32,z=DECK)
lathe('under0',[(1.86,0),(2.06,.30),(2.12,.75),(2.06,1.2),(1.98,1.40)],'woad',44,z=DECK+.02)
for z,r in((.04,1.95),(1.10,2.13)): lathe('under0',[(r,0),(r,.2)],'gold',44,z=DECK+z)
disc('under0',2.10,SF-.13,SF,'bone',56); wedge('under0',2.02,2.17,0,2*math.pi,SF-.2,SF+.05,'madder',60)
for i in range(14):
    a=2*math.pi*i/14; b=a+math.pi/14; c=a+2*math.pi/14
    tube('under0',[(2.18*math.sin(a),-2.18*math.cos(a),SF-.26),(2.16*math.sin(b),-2.16*math.cos(b),DECK+.24)],.042,'bone',6); tube('under0',[(2.16*math.sin(b),-2.16*math.cos(b),DECK+.24),(2.18*math.sin(c),-2.18*math.cos(c),SF-.26)],.042,'bone',6)
stand('under1'); lathe('under1',[(.9,-.36),(1.9,-.14),(R1,-.07),(R1,0),(1.86,.0),(.7,-.10),(.02,-.10)],'bronze',60,z=SF)
for q in(.95,1.3,1.62,1.9): wedge('under1',q,q+.035,0,2*math.pi,SF-.02,SF+.012,'gold',60)
stand('under2'); lathe('under2',[(1.0,-.4),(R1,-.2),(R1,0),(.02,.0)],'plt',10,z=SF,smooth=False)
for i in range(10): a=2*math.pi*(i+.0)/10; disc('under2',.085,SF,SF+.06,'steel',10,1.9*math.cos(a),1.9*math.sin(a))
wedge('under2',1.52,1.58,0,2*math.pi,SF,SF+.02,'dark',50)
stand('under3'); lathe('under3',[(.95,-.42),(R1-.08,-.16),(R1,-.06),(R1-.1,0),(.02,0)],'glass',12,z=SF,smooth=False); wedge('under3',R1-.02,R1+.07,0,2*math.pi,SF-.16,SF-.05,'gold',12,smooth=False)
for q in(1.55,): wedge('under3',q,q+.05,0,2*math.pi,SF,SF+.012,'tip',12,smooth=False)
stand('under4')
for i in range(12): a=rad(30*i); wedge('under4',.5,R1,a+.03,a+rad(30)-.03,SF-.34,SF-(.0 if i%2 else .05),'bone',4)
wedge('under4',1.0,R1-.25,0,2*math.pi,SF-.42,SF-.3,'madder',50); disc('under4',.7,SF-.3,SF-.02,'wood',30)
stand('under5'); wedge('under5',1.0,1.25,0,2*math.pi,SF-.42,SF-.2,'wood',50); wedge('under5',1.75,1.95,0,2*math.pi,SF-.42,SF-.2,'wood',50)
for i in range(6): a=rad(60*i+30); w=rad(17+2.2*i); wedge('under5',.75-.02*i,R1+.02,a-w,a+w,SF-.2,SF,'plt' if i%2 else 'steel',4); s,c=ang(a); disc('under5',.09,SF,SF+.07,'gold',10,1.85*s,1.85*c); disc('under5',.09,SF,SF+.07,'gold',10,1.1*s,1.1*c)
# ---- the lid on its rod: drawn lying on the skin
RL=1.42; ARM=6.35; LP=SF+.10
def rod(p): lathe(p,[(.13,0),(.13,ARM-LP-.3)],'steel',14,z=LP+.3); lathe(p,[(.24,0),(.24,.12)],'gold',20,z=LP+.92); beam(p,(-.0,-.0,ARM-.42),(0,0,ARM+.28),.46,.40,'iron')
lathe('lid0',[(RL,0),(RL,.24),(1.2,.3),(.02,.3)],'wood',44,z=LP); wedge('lid0',RL-.02,RL+.06,0,2*math.pi,LP+.04,LP+.17,'iron',50); beam('lid0',(-1.15,0,LP+.36),(1.15,0,LP+.36),.34,.14,'iron'); lathe('lid0',[(.42,.3),(.42,.46),(.2,.6)],'iron',24,z=LP); disc('lid0',RL-.05,LP-.09,LP,'madder',44); rod('lid0')
def dome(p,m,n,sm,trim): lathe(p,[(RL,0),(RL+.02,.05),(1.1,.16),(.52,.27),(.46,.46),(.24,.60),(.02,.6)],m,n,z=LP,smooth=sm); rod(p)
dome('lid1','bronze',52,True,1); [wedge('lid1',q,q+.03,0,2*math.pi,LP+z,LP+z+.03,'gold',52) for q,z in((1.24,.095),(.98,.18),(.72,.225))]
lathe('lid2',[(RL,0),(RL,.14),(.5,.3),(.42,.5),(.02,.5)],'plt2',10,z=LP,smooth=False); [disc('lid2',.07,LP+.14,LP+.22,'steel',8,1.2*math.cos(2*math.pi*i/10),1.2*math.sin(2*math.pi*i/10)) for i in range(10)]; rod('lid2')
lathe('lid3',[(RL-.06,0),(RL,.06),(.6,.36),(.02,.36)],'glass',12,z=LP,smooth=False); lathe('lid3',[(.62,.34),(.58,.44),(.24,.5)],'gold',12,z=LP); rod('lid3')
# ---- the press: a fork on the left holds the lever, a notched post on the right guides it
PV=Vector((-3.05,0,ARM)); EX=3.62
beam('postL',(-3.05,.36,DECK),(-3.05,.36,ARM+.42),.40,.30,'wood'); beam('postF',(-3.05,-.36,DECK),(-3.05,-.36,ARM+.42),.40,.30,'wood')
for y,p in((.36,'postL'),(-.36,'postF')): beam(p,(-3.05,y,ARM-.32),(-3.05,y,ARM+.34),.5,.38,'iron'); beam(p,(-3.05,y,DECK),(-3.05,y,DECK+.24),.62,.5,'iron')
[(beam(p,(-4.12,y,DECK+.10),(-3.05,y,4.75),.26,.26,'wood2'),beam(p,(-4.32,y,DECK),(-3.86,y,DECK+.0),.46,.34,'iron'),beam(p,(-3.05,y,4.38),(-3.05,y,4.78),.5,.38,'iron')) for y,p in((.36,'postL'),(-.36,'postF'))]; cyl('postF',(-3.05,-.62,ARM),(-3.05,-.3,ARM),.2,'gold',20)
beam('postR',(2.75,.44,DECK),(2.75,.44,8.25),.46,.3,'wood'); beam('postR',(2.75,.44,DECK),(2.75,.44,DECK+.24),.7,.5,'iron'); lathe('postR',[(.36,0),(.36,.12),(.03,.42)],'iron',4,x=(RY@Vector((2.75,.44,0))).x,y=(RY@Vector((2.75,.44,0))).y,z=8.22,smooth=False)
for i in range(6): beam('postR',(2.53,.25,6.05+.40*i),(2.97,.25,6.05+.40*i),.10,.12,'gold')
beam('arm',(-3.6,0,ARM),(EX-.4,0,ARM),.42,.44,'wood'); beam('arm',(-3.95,0,ARM),(-3.4,0,ARM),.7,.72,'dark'); beam('arm',(-.34,0,ARM),(-.22,0,ARM),.52,.54,'iron'); beam('arm',(.22,0,ARM),(.34,0,ARM),.52,.54,'iron'); cyl('arm',(0,-.30,ARM),(0,-.2,ARM),.15,'gold',18)
beam('arm',(2.2,0,ARM),(2.32,0,ARM),.50,.52,'iron'); cyl('arm',(EX-.42,0,ARM),(EX+.06,0,ARM),.13,'steel',14); 
for a,b,q in((.02,.16,.25),(.16,.52,.33),(.52,.66,.25)): cyl('arm',(EX+a-.1,0,ARM),(EX+b-.1,0,ARM),q,'woad' if q>.3 else 'gold',20)
# ---- two sticks on their stands: angle 0 = the tip on the ring
def stick(p,sx):
    A=Vector((sx*3.02,-2.02,3.62)); T=Vector((sx*1.20,-1.42,SF+.13)); d=(T-A); L=d.length; d.normalize()
    lathe('stand'+p,[(.34,0),(.34,.12),(.12,.2),(.12,1.72)],'iron',18,x=A.x,y=A.y,z=DECK); h=d.cross(Vector((0,0,1))).normalized(); tube('stand'+p,[A-h*.24,A+h*.24],.17,'gold',16)
    q='stick'+p; tube(q,[A-d*.62,A+d*.4],.15,'wood',12); tube(q,[A+d*.4,T-d*.1],.105,'bone',12); 
    v=[]; bpy_s=lathe(q,[(.02,-.2),(.15,-.13),(.21,0),(.15,.13),(.02,.2)],'ember',14); 
    for vv in bpy_s.data.vertices: vv.co=vv.co+T
    s2=lathe(q,[(.02,-.24),(.2,-.16),(.27,0),(.2,.16),(.02,.24)],'dark',12)
    for vv in s2.data.vertices: vv.co=vv.co+A-d*.7
    return A,h
SA={}; SA['L']=stick('L',-1); SA['R']=stick('R',1)
# ---- the ratchet wheel that rolls the sticks
WC=RY@Vector((3.55,1.55,3.1)); 
def wheel(part,ph):
    v=[];f=[];n=48
    pr=[]
    for i in range(12):
        a=2*math.pi*i/12+ph; pr+=[(1.02,a),(.80,a+.05),(.86,a+.28),(.94,a+.42)]
    N=len(pr)
    for y in(-.13,.13): v+=[WC+Vector((r*math.sin(a),y,r*math.cos(a))) for r,a in pr]
    v+=[WC+Vector((.56*math.sin(a),y,.56*math.cos(a))) for y in(-.13,.13) for r,a in pr]
    for i in range(N):
        j=(i+1)%N; f+=[(i,j,N+j,N+i),(2*N+i,2*N+j,j,i),(3*N+i,3*N+j,N+j,N+i),(2*N+i,2*N+j,3*N+j,3*N+i)]
    add(part,v,f,'gold')
    for k in range(4):
        a=ph+k*math.pi/2; tube(part,[WC,WC+Vector((.62*math.sin(a),0,.62*math.cos(a)))],.085,'wood',8)
    tube(part,[WC+Vector((0,-.24,0)),WC+Vector((0,.1,0))],.18,'iron',14)
beam('wheelS',WC+Vector((-.42,.24,DECK-3.1)),WC+Vector((0,.24,.2)),.2,.18,'wood',False); beam('wheelS',WC+Vector((.42,.24,DECK-3.1)),WC+Vector((0,.24,.2)),.2,.18,'wood',False)
# ---- four shields to strike: shut, half, open, foot
SH=[]
def shield(i,a):
    p=f'sh{i}'; s,c=ang(rad(a)); t=rad(50); n=Vector((s*math.cos(t),c*math.cos(t),math.sin(t))); C=Vector((s*4.42,c*4.42,DECK+.42)); X=Vector((-c,s,0)); X=X if X.x>0 else -X; Yv=n.cross(X); Yv=Yv if Yv.z>0 else -Yv
    def ring(prof,m,k=36,sm=True):
        o=lathe(p,prof,m,k,smooth=sm)
        for vv in o.data.vertices: q=vv.co.copy(); vv.co=C+X*q.x+Yv*q.y+n*q.z
    col_=['woad','verd','bone','madder'][i]
    ring([(.80,-.10),(.80,.05),(.70,.10)],'iron'); ring([(.70,.02),(.68,.12),(.3,.19),(.02,.2)],col_)
    ink='bone' if i!=2 else 'dark'
    def bar(x0,y0,x1,y1,w): 
        A=Vector((x0,y0));B=Vector((x1,y1));d=(B-A).normalized();e=Vector((-d.y,d.x))*w/2; add(p,[C+X*q.x+Yv*q.y+n*.225 for q in(A-e,A+e,B+e,B-e)],[(0,1,2,3)],ink,True)
    g=[.075,.17,.30,.075][i]
    bar(-.36,-g,.36,-g,.10); bar(-.36,g,.36,g,.10)
    if i==3: bar(0,.42,0,.17,.10); bar(-.13,.30,0,.16,.08); bar(.13,.30,0,.16,.08)
    s0=C-n*.12; beam('shB',s0-n*.05+Vector((0,0,-.1)),s0+Vector((-s*.35,-c*.35,-.46)),.5,.3,'wood2',False); SH.append((i,a,tuple(C),tuple(n)))
for i,a in enumerate((-51,-17,17,51)): shield(i,a)
# ---- the loose things, each on its own at the origin, four ways up
def loose():
    for k in range(4):
        q=Matrix.Rotation(k*1.13,4,'Z')@Matrix.Rotation(.35*k,4,'X')
        L=.34; tips=[Vector((0,0,1)),Vector((.943,0,-.333)),Vector((-.471,.816,-.333)),Vector((-.471,-.816,-.333))]
        for t in tips:
            t=q@t; w=t.cross(Vector((0,0,1)) if abs(t.z)<.9 else Vector((1,0,0))).normalized(); u=t.cross(w); v=[w*.085,u*.085,-w*.085,-u*.085,t*L]; add(f'lz2_{k}',[p+Vector((0,0,.13)) for p in v],[(0,1,4),(1,2,4),(2,3,4),(3,0,4),(0,1,2,3)],'steel' if t.z>.2 else 'iron')
        o=lathe(f'lz3_{k}',[(.02,-.22),(.09,-.14),(.13,.02),(.12,.14),(.05,.2)],'bone',9)
        for vv in o.data.vertices: vv.co=(Matrix.Rotation(k*.9,4,'Z')@Matrix.Rotation(1.35,4,'X'))@vv.co+Vector((0,0,.1))
        o=lathe(f'lz4_{k}',[(.17,-.025),(.17,.025)],'gold',16)
        o2=lathe(f'lz4_{k}',[(.09,.02),(.09,.034)],'bronze',12)
        for oo in(o,o2):
            for vv in oo.data.vertices: vv.co=(Matrix.Rotation(k*1.3,4,'Z')@Matrix.Rotation([.0,.25,.6,1.1][k],4,'X'))@vv.co+Vector((0,0,.06+.05*k))
loose()
# ---- render set-up
r=sc.render; r.engine='CYCLES'; sc.cycles.device='CPU'; sc.cycles.samples=int(os.environ.get('SPP','20')); sc.cycles.use_denoising=False; sc.cycles.max_bounces=0; r.film_transparent=True; r.resolution_x,r.resolution_y=W,H; r.image_settings.file_format='PNG'; r.image_settings.color_mode='RGBA'; sc.view_settings.view_transform='Standard'; r.threads_mode='FIXED'; r.threads=int(os.environ.get('THR','4'))
cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=W/PX; co=bpy.data.objects.new('c',cam); col.objects.link(co); sc.camera=co
U=Vector((0,math.sin(EL),math.cos(EL))); F=Vector((0,math.cos(EL),-math.sin(EL))); ctr=U*CZ; co.location=ctr-F*40; co.rotation_euler=(math.pi/2-EL,0,0); cam.clip_end=100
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
    xs=[W/2+p.x*PX for p in pts]; ys=[H/2-(p.dot(U)-CZ)*PX for p in pts]; b=[max(0,min(xs)-8),max(0,min(ys)-8),min(W,max(xs)+8),min(H,max(ys)+8)]
    r.use_border=True; r.use_crop_to_border=False; r.border_min_x,r.border_max_x=b[0]/W,b[2]/W; r.border_min_y,r.border_max_y=1-b[3]/H,1-b[1]/H
    bpy.ops.render.render(write_still=True)
    if hold: # ink lines ignore hold-outs, so trim them with a second pass that has no lines
        from PIL import Image,ImageFilter,ImageChops
        r.use_freestyle=False; q=sc.cycles.samples; sc.cycles.samples=6; r.filepath=OUT+f'/_m{os.getpid()}.png'; bpy.ops.render.render(write_still=True); r.use_freestyle=True; sc.cycles.samples=q
        m=Image.open(r.filepath).getchannel('A').filter(ImageFilter.MaxFilter(3)); os.remove(r.filepath); f=f'{OUT}/{name}.png'; i=Image.open(f); i.putalpha(ImageChops.multiply(i.getchannel('A'),m)); i.save(f)
def move(part,v):
    for o in P[part]: o.location=v
def turn(part,C,ax,q):
    M=Matrix.Translation(C)@Matrix.Rotation(q,4,ax)@Matrix.Translation(-C)
    for o in P[part]: o.matrix_world=M
AX=(RY@Vector((0,1,0))).normalized(); PW=RY@PV; LIFT=1.15; NA=17; NS=13; SUP=rad(62)
def arm(h): turn('arm',PW,AX,-math.asin(h/abs(PV.x)))
def stk(s,u): A,h=SA[s]; turn('stick'+s,A,h,u*SUP)
if __name__=='__main__':
    json.dump(dict(px=PX,w=W,h=H,cz=CZ,el=30,yaw=13,deck=DECK,sf=SF,arm=ARM,lift=LIFT,na=NA,ns=NS,nw=9,r1=R1,rl=RL,pv=list(PW),sh=SH,wc=list(WC),tips=[[-1.20,-1.42],[1.20,-1.42]]),open(OUT+'/geo.json','w'))
    if ONLY and ONLY[0]=='all':
        w,l,h=int(ONLY[1]),int(ONLY[2]),float(ONLY[3]); ONLY=[]; wheel('wheel',0); arm(h); move(f'lid{l}',(0,0,h)); stk('L',.6); stk('R',.0)
        shot('all%d%d'%(w,l),['base','wheelS','wheel','postL','postR','postF','arm',f'under{w}',f'lid{l}','standL','standR','stickL','stickR','shB']+[f'sh{i}' for i in range(4)]); sys.exit()
    for k in('base','wheelS','postL','postR','postF','standL','standR','shB')+tuple(f'under{i}' for i in range(6))+tuple(f'lid{i}' for i in range(4)): shot(k,[k])
    for i in range(NA): arm(LIFT*i/(NA-1)); shot(f'arm_{i:02d}',['arm'])
    for s in 'LR':
        for i in range(NS): stk(s,i/(NS-1)); shot(f'stick{s}_{i:02d}',['stick'+s])
    for i in range(9):
        for o in P.pop('wheel',[]): bpy.data.objects.remove(o)
        wheel('wheel',rad(10*i)); shot(f'wheel_{i}',['wheel'])
    for i in range(4):
        n=Vector(SH[i][3])
        for j in range(3): move(f'sh{i}',-n*.13*j); shot(f'sh{i}_{j}',[f'sh{i}'])
    for t in(2,3,4):
        for k in range(4): shot(f'lz{t}_{k}',[f'lz{t}_{k}'])
