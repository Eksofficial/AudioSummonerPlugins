# Testudo's machine in Blender (bpy 5.x). python3 -I machine.py <outdir> [part ...]   Renders every moving part as its own flat layer.
import bpy, math, sys, os, json
from mathutils import Vector, Matrix
OUT=sys.argv[1]; ONLY=sys.argv[2:]; os.makedirs(OUT,exist_ok=True)
PX=106; W,H=1290,1190; EL=math.radians(30); YAW=math.radians(13); CZ=2.70  # pixels per unit at 2x; centre height on screen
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

# ---- the cart: a bow-fronted timber deck on wheels, with an open hall behind the wall of shields
DECK=1.42; RC=8.6; FY=-2.25; RS=[.70,.79,.89,1.0,1.12]; GAP=.08; DOUT=1.30   # shield sizes, small to large; how far in front of them the hands are hinged
tot=2*sum(RS)+4*GAP; s=-tot/2; PH=[]
for q in RS: s+=q; PH.append(s/RC); s+=q+GAP
def arc(ph,out=0,z=0): return Vector(((RC+out)*math.sin(ph),FY+RC-(RC+out)*math.cos(ph),z))   # along the front, `out` toward the viewer
HX=4.86; BY_=2.55; PM=max(abs(PH[0])+RS[0]/RC,abs(PH[-1])+RS[-1]/RC)+.01
def slab(part,out,z0,z1,m,x=HX,by=BY_):
    n=26; e=math.asin(min(.99,x/(RC+out))); P0=[arc(-e+2*e*i/n,out) for i in range(n+1)]+[Vector((x,by,0)),Vector((-x,by,0))]; k=len(P0)
    return add(part,[p+Vector((0,0,z0)) for p in P0]+[p+Vector((0,0,z1)) for p in P0],[tuple(range(k)),tuple(range(k,2*k))]+[(i,(i+1)%k,k+(i+1)%k,k+i) for i in range(k)],m)
for sx in(-1,1): # wheels, seen from the front
    for x,r in((3.55,.78),(1.25,.0)):
        if not r: continue
        C=Vector((sx*x,arc(math.asin(x/RC),1.32).y,r)); 
        def whl(p,q0,r0,r1,m,y0,y1,n=36):
            v=[];f=[]
            for y in(y0,y1):
                for rr in(r0,r1): v+=[C+Vector((rr*math.cos(2*math.pi*i/n),y,rr*math.sin(2*math.pi*i/n))) for i in range(n)]
            for i in range(n):
                j=(i+1)%n; f+=[(i,j,n+j,n+i),(2*n+i,3*n+i,3*n+j,2*n+j),(n+i,n+j,3*n+j,3*n+i),(i,2*n+i,2*n+j,j)]
            add(p,v,f,m)
        whl('base',0,.66,.80,'iron',-.17,.17); whl('base',0,.50,.68,'wood2',-.13,.13)
        for i in range(8): a=math.pi*i/4+.2; tube('base',[C,C+Vector((.56*math.cos(a),0,.56*math.sin(a)))],.065,'wood',8)
        tube('base',[C+Vector((0,-.26,0)),C+Vector((0,.2,0))],.19,'gold',18)
slab('base',1.18,.74,.84,'iron',HX-.06); slab('base',1.12,.78,DECK-.1,'groove',HX-.1)
n=30; e=math.asin((HX-.02)/(RC+1.2))
for i in range(n): # boards round the bow
    a,b=-e+2*e*(i+.04)/n,-e+2*e*(i+.96)/n; v=[arc(a,1.0,.84),arc(a,1.22,.84),arc(b,1.22,.84),arc(b,1.0,.84)]; v+=[q+Vector((0,0,DECK-.98)) for q in v]
    add('base',v,[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],'plank' if (i*2)%5 else 'plank2')
slab('base',1.30,DECK-.14,DECK,'iron',HX+.03); slab('base',1.16,DECK-.05,DECK+.02,'dk1',HX-.12)
for i in range(1,17): # deck seams
    x=-HX+i*2*HX/17; beam('base',(x,arc(math.asin(x/RC),1.1).y,DECK+.022),(x,BY_-.1,DECK+.022),.035,.012,'groove',False)
RZ=3.62 # where the roof sits
for i in range(19): x=-4.5+i*.5; beam('base',(x,2.36,DECK),(x,2.36,RZ-.15),.16,.52,'hall' if i%2 else 'hall2',False)
beam('base',(-HX+.05,2.36,RZ-.06),(HX-.05,2.36,RZ-.06),.42,.34,'wood2',False)
for sx in(-1,1):
    for y in(2.36,.55,arc(PM,-.55).y+.1): beam('base',(sx*(HX-.22),y,DECK),(sx*(HX-.22),y,RZ-.1),.34,.34,'wood',False); beam('base',(sx*(HX-.22),y,DECK),(sx*(HX-.22),y,DECK+.2),.48,.48,'iron',False)
    beam('base',(sx*(HX-.22),2.36,RZ-.1),(sx*(HX-.22),arc(PM,-.55).y-.1,RZ-.1),.32,.24,'wood2',False); beam('base',(sx*(HX-.22),1.9,DECK+.3),(sx*(HX-.22),.65,RZ-.5),.16,.16,'wood2',False)
for x in(-3.2,0,3.2): beam('base',(x-.22,2.36,RZ+.06),(x+.22,2.36,RZ+.06),.5,.2,'iron',False)
# the trough of coals in the hall
beam('base',(-3.9,.9,DECK+.16),(3.9,.9,DECK+.16),.95,.30,'iron',False); beam('base',(-3.8,.9,DECK+.29),(3.8,.9,DECK+.29),.72,.06,'groove',False)
# ---- the rail the shields are hung on, and the rail the hands are hinged on
m_=[arc(-PM+2*PM*i/30,-.34,DECK+.62) for i in range(31)]; tube('rack',m_,.10,'wood2',8)
edge=[-PM]+[(PH[i]*RC+RS[i]+GAP/2)/RC for i in range(4)]+[PM]
for a in edge: p=arc(a,-.34); beam('rack',p+Vector((0,0,DECK)),p+Vector((0,0,DECK+1.02)),.2,.2,'wood',False); lathe('rack',[(.15,0),(.15,.07),(.03,.2)],'gold',8,x=p.x,y=p.y,z=DECK+1.0)
PZ=DECK+.24
tube('hinge',[arc(-PM+2*PM*i/40,DOUT-.17,PZ) for i in range(41)],.075,'steel',10)
for a in edge: p=arc(a,DOUT-.17); beam('hinge',p+Vector((0,0,DECK)),p+Vector((0,0,PZ+.12)),.18,.18,'iron',False)
# ---- five shields, six kinds of wall
TILT=rad(17)
def frame(ph): s,c=math.sin(ph),math.cos(ph); n=Vector((s*math.cos(TILT),-c*math.cos(TILT),math.sin(TILT))); X=Vector((c,s,0)); return X,(n.cross(X) if n.cross(X).z>0 else X.cross(n)),n
SC=[]
def shield(i,w):
    p=f'sh{w}_{i}'; R=RS[i]; ph=PH[i]; X,Y,n=frame(ph); C=arc(ph,0,DECK+.16+R*math.cos(TILT)); 
    if w==0: SC.append((tuple(C),R,ph,tuple(n)))
    def L(o):
        for vv in o.data.vertices: q=vv.co.copy(); vv.co=C+X*q.x+Y*q.y+n*q.z
        return o
    rimw=lambda r0,r1,z0,z1,m:L(wedge(p,r0,r1,0,2*math.pi,z0,z1,m,48)); ring=lambda prof,m,k=44,sm=True,rot=0:L(lathe(p,prof,m,k,smooth=sm)); dsc=lambda r,z0,z1,m,x=0,y=0,k=10:L(disc(p,r,z0,z1,m,k,x,y,False))
    def poly(pts,z0,z1,m): k=len(pts); return L(add(p,[(a,b,z0) for a,b in pts]+[(a,b,z1) for a,b in pts],[tuple(range(k)),tuple(range(k,2*k))]+[(q,(q+1)%k,k+(q+1)%k,k+q) for q in range(k)],m))
    def box(x0,y0,x1,y1,w_,z0,z1,m): A=Vector((x0,y0));B=Vector((x1,y1));d=(B-A).normalized();e=Vector((-d.y,d.x))*w_/2; return poly([tuple(A-e),tuple(B-e),tuple(B+e),tuple(A+e)],z0,z1,m)
    def planks(m1,m2,k,z0,z1,r):
        w_=2*r/k
        for q in range(k):
            x0,x1=-r+q*w_+.012,-r+(q+1)*w_-.012; pts=[]; f=lambda x:math.sqrt(max(0,r*r-x*x)); g=[x0+(x1-x0)*t/4 for t in range(5)]; pts=[(x,-f(x)) for x in g]+[(x,f(x)) for x in g[::-1]]; pts=[a for j,a in enumerate(pts) if j==0 or (Vector(a)-Vector(pts[j-1])).length>1e-4]; poly(pts,z0,z1,m1 if q%2 else m2)
    if w==0: # palms: carved hands nailed to a board, for the others to clap
        rimw(R-.09,R,-.12,.10,'iron'); planks('dk2','dk1',5,-.05,.07,R-.07)
        ks=[(-.40,-.12,.28),(.40,-.12,-.28),(0,.10,0)]; h=R*.76
        for x,y,t in ks:
            x*=R;y*=R; M=lambda a,b:(x+h*(a*math.cos(t)-b*math.sin(t)),y+h*(a*math.sin(t)+b*math.cos(t)))
            z=.11 if x else .20; poly([M(-.30,-.50),M(.30,-.50),M(.36,-.05),M(.33,.22),M(-.33,.22),M(-.36,-.05)],.05,z+.10,'hand'); poly([M(-.24,-.78),M(.24,-.78),M(.30,-.48),M(-.30,-.48)],.05,z+.13,'leath')
            for f_,l in((-.26,.62),(-.085,.76),(.09,.74),(.26,.58)): poly([M(f_-.075,.20),M(f_+.075,.20),M(f_*1.15+.06,.20+l*.7),M(f_*1.15,.24+l*.75),M(f_*1.15-.06,.20+l*.7)],.05,z+.07,'hand')
            sg=1 if x<=0 else -1; poly([M(sg*.30,-.34),M(sg*.36,-.08),M(sg*.62,.18),M(sg*.70,.10),M(sg*.52,-.24)],.05,z+.08,'hand')
    if w==1: # hide, laced over a hoop
        ring([(R*.86,-.30),(R,-.12),(R,.05)],'wood2'); rimw(R-.07,R+.02,-.02,.10,'madder'); ring([(R-.07,.06),(R*.55,.12),(.02,.135)],'hide')
        for q in range(12): a=2*math.pi*q/12; dsc(.05,.10,.15,'gold',(R-.035)*math.cos(a),(R-.035)*math.sin(a),8)
        L(wedge(p,R*.62,R*.68,0,2*math.pi,.10,.135,'madder',40)); 
        for q in range(8): a=math.pi/4*q+math.pi/8; l,w_=R*(.52 if q%2 else .38),.17; poly([(R*.13*math.cos(a-.6),R*.13*math.sin(a-.6)),(l*math.cos(a),l*math.sin(a)),(R*.13*math.cos(a+.6),R*.13*math.sin(a+.6))],.10,.150,'madder')
        dsc(R*.12,.12,.17,'gold',0,0,16)
    if w==2: # bronze, spun in rings, with a boss
        ring([(R,-.05),(R+.01,.0),(R*.72,.09),(R*.36,.15),(R*.33,.24),(R*.20,.36),(.02,.40)],'bronze',56)
        for q in(.93,.82,.70,.58,.46): z=.0+(1-q)*.30; L(wedge(p,R*q,R*q+.022,0,2*math.pi,z-.02,z+.03,'gold',56))
    if w==3: # oak and iron
        planks('oak','oak2',6 if i<2 else 7,-.12,.08,R-.02); rimw(R-.07,R+.02,-.14,.10,'iron'); box(-R*.98,0,R*.98,0,.15,.06,.13,'iron'); box(0,-R*.98,0,R*.98,.15,.06,.128,'iron'); ring([(R*.27,.06),(R*.25,.2),(.12,.28),(.02,.29)],'gold',24)
        for q in(-.75,-.5,.5,.75): dsc(.035,.12,.16,'gold',R*q,0,8); dsc(.035,.12,.16,'gold',0,R*q,8)
    if w==4: # beaten iron with a spike
        ring([(R,-.08),(R,.02),(R*.55,.14),(R*.2,.16),(R*.16,.24),(.02,.52)],'plt',11,False); rimw(R-.06,R+.03,-.1,.05,'dark')
        for q in range(11): a=2*math.pi*(q+.5)/11; dsc(.045,.03,.08,'steel',(R-.1)*math.cos(a),(R-.1)*math.sin(a),8)
    if w==5: # a tortoise's own shell
        ring([(R,-.08),(R,.02),(R*.8,.14),(R*.45,.26),(.02,.30)],'groove',36); HZ=lambda r:.30*(1-(r/R)**2.2)+.02
        def cell(pts,m):
            c=sum((Vector(q) for q in pts),Vector((0,0)))/len(pts); v=[];k=len(pts)
            for s_,u in((1,-.02),(.93,.05),(.55,.085)): v+=[(c.x+(a-c.x)*s_,c.y+(b-c.y)*s_,HZ(math.hypot(c.x+(a-c.x)*s_,c.y+(b-c.y)*s_))+u) for a,b in pts]
            L(add(p,v,[tuple(range(2*k,3*k))]+[(j*k+q,j*k+(q+1)%k,(j+1)*k+(q+1)%k,(j+1)*k+q) for j in range(2) for q in range(k)],m))
        hx=lambda x,y,r,t=0:[(x+r*math.cos(t+math.pi/3*q),y+r*math.sin(t+math.pi/3*q)) for q in range(6)]
        cell(hx(0,0,R*.36),'trt3')
        for q in range(6):
            a0,a1=math.pi/3*q,math.pi/3*(q+1); r0,r1=R*.39,R*.80; k=5; cell([(r0*math.cos(a0),r0*math.sin(a0)),(r0*math.cos(a1),r0*math.sin(a1))][::-1]+[(r1*math.cos(a0+.04+(a1-a0-.08)*t/k),r1*math.sin(a0+.04+(a1-a0-.08)*t/k)) for t in range(k+1)],'trt2' if q%2 else 'trt1')
        for q in range(14): a0,a1=2*math.pi*q/14+.02,2*math.pi*(q+1)/14-.02; cell([(R*.83*math.cos(a1),R*.83*math.sin(a1)),(R*.83*math.cos(a0),R*.83*math.sin(a0)),(R*1.0*math.cos(a0),R*1.0*math.sin(a0)),(R*1.0*math.cos(a1),R*1.0*math.sin(a1))],'trt3' if q%2 else 'trt1')
for w in range(6):
    for i in range(5): shield(i,w)
# ---- one arm, five things in its hand. Angle 0 lies flat toward the wall
AL=1.10; A0=rad(33); A1=rad(196); NA=8
def armparts(i,b):
    ph=PH[i]; p=f'arm'; s,c=math.sin(ph),math.cos(ph); O=arc(ph,DOUT-.17,PZ); inn=Vector((-s,c,0)); side=Vector((c,s,0)); up=Vector((0,0,1))
    T=lambda a,x,z:O+inn*a+side*x+up*z  # along the arm, across, off its back
    BIG=1.32
    def bx(a0,a1,x0,x1,z0,z1,m,t1=1):
        if m in('hand','iron','steel') and b<4 or m=='leath': a0,a1=[AL-.14+(q-AL+.14)*BIG for q in(a0,a1)]; x0,x1,z0,z1=[q*BIG for q in(x0,x1,z0,z1)]
        add(p,[T(a0,x0,z0),T(a0,x1,z0),T(a0,x1,z1),T(a0,x0,z1),T(a1,x0*t1,z0*t1),T(a1,x1*t1,z0*t1),T(a1,x1*t1,z1*t1),T(a1,x0*t1,z1*t1)],[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],m)
    tube(p,[T(0,-.11,0),T(0,.11,0)],.13,'gold',14); bx(0,AL-.18,-.07,.07,-.06,.07,'wood'); bx(AL-.36,AL-.14,-.11,.11,-.10,.11,'leath')
    if b==0:
        bx(AL-.14,AL+.16,-.15,.15,-.045,.06,'hand'); [bx(AL+.17,AL+.17+l,x-.033,x+.033,-.035,.045,'hand',1) for x,l in((-.115,.20),(-.038,.27),(.039,.26),(.116,.19))]; add(p,[T(AL-.14+0.1320,0.1848,-0.0528),T(AL-.14+0.2904,0.1848,-0.0528),T(AL-.14+0.4488,0.3564,-0.0660),T(AL-.14+0.3432,0.3828,-0.0660),T(AL-.14+0.1320,0.1848,0.0660),T(AL-.14+0.2904,0.1848,0.0660),T(AL-.14+0.4488,0.3564,0.0396),T(AL-.14+0.3432,0.3828,0.0396)],[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],'hand')
    else:
        bx(AL-.14,AL+.12,-.14,.14,-.13,.10,'hand' if b!=1 else 'iron'); [bx(AL+.10,AL+.19,x-.032,x+.032,-.10,.06,'hand' if b!=1 else 'steel') for x in(-.105,-.035,.035,.105)]
    if b==2: tube(p,[T(AL-.2,0,-.02),T(AL+.78,0,-.02)],.055,'bone',8); tube(p,[T(AL+.70,0,-.02),T(AL+.92,0,-.02)],.10,'ember',12)
    if b==3: tube(p,[T(AL,0,-.02),T(AL+.36,0,-.02)],.045,'bone',8); q=lathe(p,[(.04,-.17),(.15,-.11),(.19,0),(.15,.11),(.04,.17)],'madder',14); [setattr(v,'co',T(AL+.46,v.co.x,v.co.y-.02)+inn*v.co.z) for v in q.data.vertices]
    if b==4: bx(AL+.16,AL+.22,-.17,.17,-.06,.04,'gold'); bx(AL+.22,AL+.66,-.075,.075,-.02,.02,'steel'); add(p,[T(AL+.66,-.075,-.02),T(AL+.66,.075,-.02),T(AL+.66,.075,.02),T(AL+.66,-.075,.02),T(AL+.84,0,0)],[(0,1,2,3),(0,1,4),(1,2,4),(2,3,4),(3,0,4)],'steel')
    return O,side
# ---- the roof: a tortoise shell of plates, hinged at the back
RA,RB,RH=HX+.22,2.52,1.80; HG=Vector((0,2.36,RZ+.06)); CYR=2.36-RB+.12
def dome(u,v,lift=0): r=min(.998,math.hypot(u,v)); z=RH*(1-r**2.5)**.62; q=Vector((RA*u,CYR+RB*v,RZ+.12+z)); nn=Vector((u/RA*2,v/RB*2,.45*(1.02-r)+.12)).normalized(); return q+nn*lift
def scute(pts,m,sub=4,h=.10,rim=False):
    q=[]; k=len(pts)
    for j in range(k): a,b=Vector(pts[j]),Vector(pts[(j+1)%k]); q+=[a.lerp(b,t/sub) for t in range(sub)]
    c=sum(q,Vector((0,0)))/len(q); k=len(q); v=[]; lv=((.985,-.04),(.955,h*.55),(.72,h),(.66,h*1.5),(.30,h*1.65)) if not rim else ((.97,-.05),(.90,h),(.5,h*1.1))
    for s_,u in lv: v+=[dome(*(c+(a-c)*s_),u) for a in q]
    f=[(j*k+i,j*k+(i+1)%k,(j+1)*k+(i+1)%k,(j+1)*k+i) for j in range(len(lv)-1) for i in range(k)]; g=len(lv)-1; v.append(dome(*c,lv[-1][1])); f+=[(g*k+i,g*k+(i+1)%k,len(v)-1) for i in range(k)]
    add('roof',v,f,m,smooth=False)
v=[];f=[];n=64; rs=[1,.985,.95,.88,.78,.62,.42,.2]
for r_ in rs: v+=[dome(r_*math.cos(2*math.pi*i/n),r_*math.sin(2*math.pi*i/n),-.03) for i in range(n)]
f=[(j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i) for j in range(len(rs)-1) for i in range(n)]+[tuple(range((len(rs)-1)*n,len(rs)*n)),tuple(range(n))]; add('roof',v,f,'groove')
sm_=[-.80,-.475,-.16,.16,.475,.80]; mid=[-.64,-.318,0,.318,.64]; RI=.815
for k in range(5): scute([(sm_[k],-.20),(mid[k],-.31),(sm_[k+1],-.20),(sm_[k+1],.20),(mid[k],.31),(sm_[k],.20)],'sc3' if k%2==0 else 'sc1')
AN=[math.pi-.0,2.42,1.93,math.pi/2,math.pi-1.93,math.pi-2.42,0]
def ringp(a): return (RI*math.cos(a),RI*math.sin(a))
for sg in(1,-1):
    T=lambda q:[(a,b*sg) for a,b in q]
    for k in range(4): a0,a1=AN[k+1],AN[k+2]; scute(T([(mid[k],.31),(sm_[k+1],.20),(mid[k+1],.31)]+[ringp(a1+(a0-a1)*t/4) for t in range(5)]),'sc2' if k%2 else 'sc1',2)
    scute(T([(sm_[0],.20),(mid[0],.31)]+[ringp(AN[1]+(AN[0]-.0-AN[1])*t/5) for t in range(6)]+[(sm_[0],.0)]),'sc2',2); scute(T([(mid[4],.31),(sm_[5],.20),(sm_[5],.0)]+[ringp((AN[5])*t/5) for t in range(6)]),'sc1',2)
for k in range(26): a0,a1=2*math.pi*k/26,2*math.pi*(k+1)/26; scute([(.835*math.cos(a),.835*math.sin(a)) for a in(a1,a0)]+[(.995*math.cos(a),.995*math.sin(a)) for a in(a0,(a0+a1)/2,a1)],'rim1' if k%2 else 'rim2',2,.09,True)
for k in range(26): # iron nails round the rim
    a=2*math.pi*(k+.5)/26; q=dome(.93*math.cos(a),.93*math.sin(a),.08); o=lathe('roof',[(.07,0),(.05,.05),(.01,.07)],'gold',8); [setattr(vv,'co',vv.co+q) for vv in o.data.vertices]
NR=11; OPEN=rad(33)
# ---- render set-up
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

def turn(part,C,ax,q):
    M=Matrix.Translation(C)@Matrix.Rotation(q,4,ax)@Matrix.Translation(-C)
    for o in P[part]: o.matrix_world=M
def clear(part):
    for o in P.pop(part,[]): bpy.data.objects.remove(o)
def arm(i,b,u): clear('arm'); O,sd=armparts(i,b); turn('arm',O,sd,A0+(A1-A0)*u)
def prop(u): # the two iron arms that hold the roof up: they slide out of the side beams
    clear('prop'); M=Matrix.Translation(HG)@Matrix.Rotation(-OPEN*u,4,Vector((1,0,0)))@Matrix.Translation(-HG)
    for sx in(-1,1):
        a=Vector((sx*(HX-.22),-.15,RZ-.02)); b=M@dome(sx*.90,-.30,-.05); m_=a.lerp(b,.55); tube('prop',[a,m_],.10,'iron',12); tube('prop',[m_,b],.06,'steel',12); tube('prop',[a+Vector((-.2,0,0)),a+Vector((.2,0,0))],.15,'gold',14); tube('prop',[m_-(b-a).normalized()*.06,m_+(b-a).normalized()*.06],.125,'gold',12)
def roof(u): turn('roof',HG,Vector((1,0,0)),-OPEN*u)
if __name__=='__main__':
    json.dump(dict(px=PX,w=W,h=H,cz=CZ,deck=DECK,sh=SC,rz=RZ,na=NA,nr=NR,dout=DOUT,pz=PZ,ph=PH,rs=RS,rc=RC,fy=FY,hx=HX,open=33),open(OUT+'/geo.json','w'))
    if ONLY and ONLY[0]=='all': # all <wall> <roof 0..1> <striker>
        w=[int(q) for q in ONLY[1].split(',')]; w=w*5 if len(w)==1 else w; ro=float(ONLY[2]); b=int(ONLY[3]); ONLY=[]; roof(ro); prop(ro); names=[]
        for i in range(5):
            for j in range(3): arm(i,b,0 if i==2 and j==1 else 1); n_=f'a{i}{j}'; P[n_]=P.pop('arm'); d=(j-1)*RS[i]*.62; [setattr(o,'matrix_world',Matrix.Translation(Vector((math.cos(PH[i])*d,math.sin(PH[i])*d,0)))@o.matrix_world) for o in P[n_]]; names.append(n_)
        shot('all_%s_%d'%(ONLY and '' or '-'.join(map(str,w)),int(ro*10)),['base','prop','roof','rack','hinge']+[f'sh{w[i]}_{i}' for i in range(5)]+names); sys.exit()
    for k in('base','rack','hinge')+tuple(f'sh{w}_{i}' for w in range(6) for i in range(5)): shot(k,[k])
    for r_ in range(NR):
        roof(r_/(NR-1)); shot(f'roof_{r_:02d}',['roof'])
        if r_: prop(r_/(NR-1)); shot(f'prop_{r_:02d}',['prop'])
    for b in range(5):
        for i in range(5):
            for f_ in range(NA):
                nm=f'arm{b}_{i}_{f_}'
                if ONLY and not any(nm.startswith(q) for q in ONLY): continue
                arm(i,b,f_/(NA-1)); shot(nm,['arm'])
