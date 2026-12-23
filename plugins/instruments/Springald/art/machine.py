# Springald's machine in Blender (bpy 5.x). python3 -I machine.py <outdir> [part ...]   Renders every moving part as its own flat layer.
import bpy, math, sys, os, json
from mathutils import Vector, Matrix
OUT=sys.argv[1]; ONLY=sys.argv[2:]; os.makedirs(OUT,exist_ok=True)
PX=106; W,H=1200,1190; EL=math.radians(30); YAW=math.radians(13); CZ=3.24  # pixels per unit at 2x; centre height on screen
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; col=sc.collection
PAL=dict(stone=(0x6a,0x62,0x86),stone2=(0x58,0x50,0x74),deck=(0x4a,0x43,0x63),groove=(0x1d,0x18,0x2b),bone=(0xf0,0xe4,0xc8),ink=(0x9c,0x3f,0x5e),wood=(0x9c,0x62,0x3e),wood2=(0x84,0x50,0x33),iron=(0x54,0x5a,0x70),dark=(0x38,0x3b,0x4e),verd=(0x4f,0xb8,0xa0),verd2=(0x3a,0x92,0x82),gold=(0xe2,0xb8,0x62),tip=(0xd9,0xdc,0xff),ember=(0xff,0x7a,0x3c),bronze=(0xd9,0x9a,0x4a),glass=(0xa9,0xe6,0xf2),water=(0x2f,0x6f,0xa8),foam=(0xbf,0xe4,0xf2),slab=(0x8f,0x88,0xa6),steel=(0xcf,0xd4,0xe6),woad=(0x4f,0x8f,0xd0),woad2=(0x3c,0x72,0xb4),madder=(0xb8,0x3f,0x52),plank=(0xa8,0x6e,0x48),plank2=(0x94,0x5e,0x3c),plt=(0x7c,0x86,0xa8),plt2=(0x92,0x9c,0xbc),dk1=(0x62,0x48,0x55),dk2=(0x6e,0x52,0x5e),rope=(0xd8,0xb8,0x86),rope2=(0xb8,0x92,0x62),straw=(0xff,0xdc,0x84),straw2=(0xe6,0xbe,0x66),canvas=(0xff,0xf6,0xdc),canvas2=(0xf4,0xe6,0xc8),oak=(0xc8,0x8c,0x5e),oak2=(0xb6,0x7c,0x52),plate=(0x9e,0xaa,0xcc),plate2=(0xb2,0xbd,0xdc),brz=(0xf0,0xb4,0x5c),turf=(0x4f,0x58,0x5c),turf2=(0x48,0x50,0x56))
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
def R2(x,y): q=RY@Vector((x,y,0)); return q.x,q.y
def pole(p,prof,m,x,y,z,n=24,smooth=True): a,b=R2(x,y); return lathe(p,prof,m,n,x=a,y=b,z=z,smooth=smooth)
def block(p,x0,x1,y0,y1,z0,z1,m): return beam(p,((x0+x1)/2,y0,(z0+z1)/2),((x0+x1)/2,y1,(z0+z1)/2),x1-x0,z1-z0,m)
def poly(p,pts,z0,z1,m): # an upright prism over a flat outline
    n=len(pts); v=[RY@Vector((x,y,z)) for z in(z0,z1) for x,y in pts]; add(p,v,[tuple(range(n)),tuple(range(n,2*n))]+[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],m)
# ---- the ground: a footing of stone with its corners cut, and two rails the cart runs back on
GR=.72; HX,HY,CC=4.45,3.55,.95
def cut(k): return [(-HX+CC-0*k,-HY-k),(HX-CC,-HY-k),(HX+k,-HY+CC),(HX+k,HY-CC),(HX-CC,HY+k),(-HX+CC,HY+k),(-HX-k,HY-CC),(-HX-k,-HY+CC)]
poly('base',cut(-.10),0,.1,'groove'); poly('base',cut(-.12),.1,GR-.05,'groove')
def course(z0,z1,off,mm):
    c=cut(0); k_=[(x*(1-.5/HX),y*(1-.5/HY)) for x,y in c]
    for i in range(8):
        a,b=Vector(c[i]),Vector(c[(i+1)%8]); ia,ib=Vector(k_[i]),Vector(k_[(i+1)%8]); L=(b-a).length; n=max(1,round(L/1.15)); d=(b-a)/L; nr=Vector((d.y,-d.x)); t=[0]+[(j+off)*L/n for j in range(n) if 0<(j+off)*L/n<L]+[L]
        t=sorted(set(t))
        for j in range(len(t)-1):
            f0,f1=(t[j]+.02)/L,(t[j+1]-.02)/L; add('base',[RY@Vector((q.x,q.y,z)) for z in(z0,z1) for q in(a.lerp(b,f0),a.lerp(b,f1),ia.lerp(ib,f1),ia.lerp(ib,f0))],[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],mm[(i*3+j)%len(mm)])
course(.0,.34,0,('stone','stone2','stone')); course(.38,GR,.5,('stone2','stone','stone','stone2'))
poly('base',cut(-.46),GR-.04,GR-.01,'deck')
for i in range(-3,4): # flagstones
    for j in range(-3,3):
        x0,x1,y0,y1=i*1.12-.53,i*1.12+.53,j*1.0+.03,j*1.0+.97
        if abs(x0+x1)/2+abs(y0+y1)/2>HX+HY-CC-1.25 or max(abs(x0),abs(x1))>HX-.42 or max(abs(y0),abs(y1))>HY-.35: continue
        block('base',x0,x1,y0,y1,GR-.02,GR+.015,'deck' if (i*5+j*3)%4 else 'stone2')
for x in(-.95,.95): block('base',x-.13,x+.13,-3.1,1.4,GR,GR+.07,'iron'); block('base',x-.05,x+.05,-3.1,1.4,GR+.05,GR+.11,'gold')
for x in(-.95,.95): block('base',x-.24,x+.24,-3.22,-3.04,GR,GR+.3,'iron')
for sx in(-1,1): # bundles of spare bolts and a brazier's worth of clutter, low and out of the way
    pole('base',[(.42,0),(.47,.08),(.40,.5),(.44,.62),(.36,.62)],'wood' if sx<0 else 'wood2',sx*3.58,-2.25,GR,20)
    pole('base',[(.34,0),(.34,.03)],'groove',sx*3.58,-2.25,GR+.6,20)
    for r,h in((.45,.1),(.43,.5)): pole('base',[(r,0),(r+.01,.08)],'iron',sx*3.58,-2.25,GR+h-.06,20)
    for k in range(7):
        a=2*math.pi*k/7; x,y=sx*3.58+.2*math.cos(a),-2.25+.2*math.sin(a); l=.55+.12*((k*3)%4); cyl('base',(x,y,GR+.5),(x+.12*math.cos(a),y+.12*math.sin(a),GR+.6+l),.035,'bone',8)
        for q in range(3): b=a+q*2.09; add('base',[RY@Vector((x+.12*math.cos(a)+c*math.cos(b),y+.12*math.sin(a)+c*math.sin(b),GR+.6+l+z)) for c,z in((.0,-.24),(.11,-.2),(.11,-.03),(0,-.05))],[(0,1,2,3)],'madder' if sx<0 else 'woad')
# ---- the board that is shot at: the same frame, five faces
BY,BZ,BW,BH=2.62,GR+.42,3.55,5.95
for x in(-BW-.2,BW+.2):
    block('bframe',x-.17,x+.17,BY-.12,BY+.22,GR,BZ+BH+.42,'wood'); block('bframe',x-.27,x+.27,BY-.22,BY+.32,GR,GR+.28,'iron'); pole('bframe',[(.25,0),(.25,.1),(.03,.42)],'gold',x,BY+.05,BZ+BH+.40,4,False)
    for z in(BZ+.2,BZ+BH-.25): block('bframe',x-.22,x+.22,BY-.17,BY+.27,z,z+.2,'iron')
    beam('bframe',(x,BY+1.0,GR),(x,BY+.2,BZ+2.6),.22,.2,'wood2')
block('bframe',-BW-.15,BW+.15,BY-.06,BY+.2,BZ-.24,BZ-.02,'wood2'); block('bframe',-BW-.15,BW+.15,BY-.06,BY+.2,BZ+BH+.02,BZ+BH+.24,'wood2')
def face(k,parts):
    for x0,x1,z0,z1,d,m in parts: block(f'board{k}',x0,x1,BY-d,BY+.12,z0,z1,m)
face(0,[(-BW,BW,BZ,BZ+BH,.02,'canvas')]+[(-BW+.05+i*(2*BW-.1)/4,-BW+.05+(i+1)*(2*BW-.1)/4-.05,BZ+.05,BZ+BH-.05,.035,'canvas' if i%2 else 'canvas2') for i in range(4)])
face(1,[(-BW,BW,BZ,BZ+BH,.0,'straw2')]+[(-BW+.02,BW-.02,BZ+.03+j*BH/10,BZ+(j+1)*BH/10-.03,.05,'straw' if j%2 else 'straw2') for j in range(10)]+[(x-.06,x+.06,BZ,BZ+BH,.08,'madder') for x in(-2.4,0,2.4)])
face(2,[(-BW,BW,BZ,BZ+BH,.0,'dark')]+[(-BW+.02+i*2*BW/9,-BW+(i+1)*2*BW/9-.03,BZ+.02,BZ+BH-.02,.04,'oak' if i%3 else 'oak2') for i in range(9)])
face(3,[(-BW,BW,BZ,BZ+BH,.0,'dark')]+[(-BW+.03+i*2*BW/4,-BW+(i+1)*2*BW/4-.03,BZ+.03+j*BH/3,BZ+(j+1)*BH/3-.03,.05,'plate' if (i+j)%2 else 'plate2') for i in range(4) for j in range(3)])
face(4,[(-BW,BW,BZ,BZ+BH,.0,'gold')]+[(-BW+.14,BW-.14,BZ+.14,BZ+BH-.14,.05,'brz'),(-BW+.4,BW-.4,BZ+.4,BZ+BH-.4,.07,'brz')])
for i in range(5):
    for j in range(4): 
        q=RY@Vector((-BW+.12+i*(2*BW-.24)/4,BY-.05,BZ+.12+j*(BH-.24)/3)); o=lathe('board3',[(.06,-.03),(.06,.0),(.02,.03)],'steel',8)
        for vv in o.data.vertices: c=vv.co.copy(); vv.co=q+RY@Vector((c.x,-c.z,c.y))
# ---- the cart: two long beams, four wheels, the cheeks that hold the stock
SKX,SKY=1.78,.15; Z0,Z1=1.36,2.90; MZ=2.13
for x in(-.62,.62): block('cart',x-.14,x+.14,-2.98,.8,1.12,1.36,'wood')
for y in(-2.7,-1.5,-.2): block('cart',-.8,.8,y-.12,y+.12,1.08,1.26,'wood2')
block('cart',-.5,.5,-2.8,.7,1.22,1.3,'wood2')
for y in(-2.25,.25): cyl('cart',(-1.22,y,1.18),(1.22,y,1.18),.08,'iron',12)
def wheel_(p,x,y,r=.46):
    s=1 if x>0 else -1
    for a in range(24):
        t0,t1=a*math.pi/12,(a+1)*math.pi/12; v=[]
        for t in(t0,t1): v+=[RY@Vector((X_,y+rr*math.sin(t),1.18+rr*math.cos(t))) for X_,rr in((x-.09,r-.14),(x-.09,r),(x+.09,r),(x+.09,r-.14))]
        add(p,v,[(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],'wood' if a%6 else 'iron')
    for a in range(6): t=a*math.pi/3+.3; cyl(p,(x,y,1.18),(x,y+(r-.1)*math.sin(t),1.18+(r-.1)*math.cos(t)),.05,'wood2',8)
    cyl(p,(x-.13,y,1.18),(x+.15,y,1.18),.13,'gold',16)
for x in(-.95,.95):
    for y in(-2.25,.25): wheel_('wheelsR' if x>0 else 'wheelsL',x,y)
for x in(-.42,.42): block('cart',x-.09,x+.09,-.35,.15,1.3,1.72,'wood'); 
# the windlass stands on two cheeks at the near end
WL=Vector((0,-2.72,1.74))
for x in(-.62,.62): beam('cheek',(x,-2.72,1.3),(x,-2.72,1.94),.2,.42,'wood'); block('cheek',x-.13,x+.13,-2.96,-2.48,1.62,1.86,'iron')
def windlass(p,ph):
    cyl(p,(-.55,WL.y,WL.z),(.55,WL.y,WL.z),.17,'wood2',20)
    for x in(-.3,-.15,0,.15,.3): cyl(p,(x-.05,WL.y,WL.z),(x+.05,WL.y,WL.z),.215,'rope',20)
    for x in(-.98,.98):
        cyl(p,(x-.24 if x>0 else x-.1,WL.y,WL.z),(x+.1 if x>0 else x+.24,WL.y,WL.z),.09,'steel',12); cyl(p,(x-.08,WL.y,WL.z),(x+.08,WL.y,WL.z),.19,'gold',18)
        for k in range(4):
            a=ph+k*math.pi/2; e=(x,WL.y+.68*math.sin(a),WL.z+.68*math.cos(a)); cyl(p,(x,WL.y,WL.z),e,.055,'wood',8); cyl(p,(x,WL.y+.54*math.sin(a),WL.z+.54*math.cos(a)),(x,WL.y+.76*math.sin(a),WL.z+.76*math.cos(a)),.095,'madder',10)
# ---- the bow: a timber frame, two skeins of twisted rope, two arms
for z0,z1,q in((Z0-.30,Z0,'bowB'),(Z1,Z1+.30,'bowT')):
    block(q,-2.42,2.42,SKY-.32,SKY+.32,z0,z1,'wood')
    for x in(-2.36,-1.12,1.12,2.36): block(q,x-.1,x+.1,SKY-.36,SKY+.36,z0-.04,z1+.04,'iron')
for x in(-.98,.98): block('bowP',x-.14,x+.14,SKY-.25,SKY+.25,Z0,Z1,'wood'); 
for x in(-2.3,2.3): cyl('bowR',(x,SKY+.24,Z0),(x,SKY+.24,Z1),.07,'steel',10)
beam('bowT',(-.62,SKY-.34,Z1+.15),(.62,SKY-.34,Z1+.15),.05,.2,'madder')
for i in range(3): block('bowT',-.36+.3*i,-.24+.3*i,SKY-.39,SKY-.35,Z1+.07,Z1+.23,'gold')
def skein(p,s,tw): # eight ropes round a core, twisted by tw
    x,y=s*SKX,SKY; c=RY@Vector((x,y,0))
    tube(p,[Vector((c.x,c.y,Z0+.02)),Vector((c.x,c.y,Z1-.02))],.17,'rope2',12)
    for k in range(9):
        a=2*math.pi*k/9; pts=[]
        for i in range(19): u=i/18; w=.265-.075*math.sin(math.pi*u)*min(1,abs(tw)/2.5); t=a+s*tw*(u-.5); pts.append(Vector((c.x+w*math.cos(t),c.y+w*math.sin(t),Z0+(Z1-Z0)*u)))
        tube(p,pts,.082,'rope' if k%3 else 'madder',8)
def cap(p,s,tw):
    pole(p,[(.42,0),(.42,.1),(.3,.17)],'gold',s*SKX,SKY,Z1+.30,28); c=RY@Vector((s*SKX,SKY,Z1+.5)); a=s*tw/2+.35; d=Vector((math.cos(a),math.sin(a),0)); tube(p,[c-d*.36,c+d*.36],.075,'steel',10); pole(p,[(.1,.17),(.1,.3),(.03,.36)],'iron',s*SKX,SKY,Z1+.30,14)
ALEN=1.92
def arm_(p,s):
    x=s*SKX; e=x+s*ALEN
    beam(p,(x-s*.42,SKY,MZ),(x+s*.5,SKY,MZ),.27,.34,'wood'); beam(p,(x+s*.45,SKY,MZ),(e-s*.1,SKY,MZ),.21,.26,'wood2')
    beam(p,(x+s*.45,SKY,MZ),(x+s*.58,SKY,MZ),.31,.38,'iron'); beam(p,(e-s*.32,SKY,MZ-.0),(e+s*.05,SKY,MZ),.24,.98,'bone'); beam(p,(e-s*.36,SKY,MZ),(e-s*.26,SKY,MZ),.28,.5,'gold')
arm_('armL',-1); arm_('armR',1)
# the bar with nails that the strings can rattle on: it slides on two rods
for x in(-.72,.72): cyl('rods',(x,SKY+.2,MZ-.62),(x,1.68,MZ-.62),.05,'steel',8)
block('bar',-1.35,1.35,-.07,.07,MZ-.74,MZ-.5,'dark'); [cyl('bar',(-1.25+.25*i,0,MZ-.5),(-1.25+.25*i,0,MZ-.3+.08*(i%2)),.035,'steel',8) for i in range(11)]
# ---- the stock, which tips up toward the note
PV=RY@Vector((0,-.1,1.56))
block('stock',-.24,.24,-2.3,1.4,1.49,1.72,'wood'); 
for x in(-.19,.19): block('stock',x-.055,x+.055,-2.3,1.37,1.72,1.83,'wood2')
block('stock',-.29,.29,1.15,1.31,1.46,1.87,'gold'); block('stock',-.29,.29,-2.33,-2.17,1.46,1.87,'iron'); block('stock',-.28,.28,-.8,-.68,1.47,1.85,'iron')
# the claw that holds all four strings, at the origin
block('nut',-.17,.17,-.18,.16,-.40,-.24,'iron'); block('nut',-.13,.13,-.14,.02,-.26,.40,'iron'); [block('nut',-.17,.17,-.18,.07,-.255+.17*k-.028,-.255+.17*k+.028,'gold') for k in range(4)]; cyl('nut',(0,-.2,.0),(0,-.3,.0),.07,'gold',12)
# a bolt, tail at the origin and pointing away
def bolt(p,L,m):
    cyl(p,(0,0,0),(0,L,0),.042,'bone',10); a=RY@Vector((0,L,0)); 
    v=[RY@Vector(q) for q in((0,L+.24,0),(.085,L-.03,0),(0,L-.03,.085),(-.085,L-.03,0),(0,L-.03,-.085))]; add(p,v,[(0,1,2),(0,2,3),(0,3,4),(0,4,1),(1,2,3,4)],'steel')
    for k in range(3): b=k*2.094+math.pi/2; c,s=math.cos(b),math.sin(b); w=.012; n=(-s*w,c*w); v=[RY@Vector((c*r+n[0]*o,y,s*r+n[1]*o)) for o in(-1,1) for r,y in((.03,.02),(.17,-.06),(.17,.24),(.03,.36))]; add(p,v,[(0,1,2,3),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],m)
for k,m in enumerate(('madder','bone','woad','gold')): bolt(f'bolt{k}',.95,m)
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
    for o in P[part]: o.location=RY@Vector(v)
def turn(part,C,ax,q):
    M=Matrix.Translation(C)@Matrix.Rotation(q,4,ax)@Matrix.Translation(-C)
    for o in P[part]: o.matrix_world=M
AX=(RY@Vector((1,0,0))).normalized(); NA=11; NE=7; NW=6; NT=7; A0,A1=rad(24),rad(-34); EMAX=rad(15); TMAX=6.5
def arms(u):
    a=A0+(A1-A0)*u
    for s,p in((-1,'armL'),(1,'armR')): turn(p,RY@Vector((s*SKX,SKY,MZ)),Vector((0,0,1)),a if s>0 else -a)
def clear(p):
    for o in P.pop(p,[]): bpy.data.objects.remove(o)
if __name__=='__main__':
    json.dump(dict(px=PX,w=W,h=H,cz=CZ,el=30,yaw=13,gr=GR,board=[BY-.08,BZ,BW,BH],sk=[SKX,SKY,MZ],alen=ALEN,a0=A0,a1=A1,na=NA,ne=NE,nw=NW,nt=NT,emax=EMAX,pv=[0,-.1,1.56],wl=[0,-2.72,1.74],stock=[-2.3,1.4,1.76]),open(OUT+'/geo.json','w'))
    if ONLY and ONLY[0]=='all':
        b,u,e,t=int(ONLY[1]),float(ONLY[2]),float(ONLY[3]),float(ONLY[4]); ONLY=[]
        windlass('wl',.3); [skein('sk'+n,s,t) or cap('cap'+n,s,t) for s,n in((-1,'L'),(1,'R'))]; arms(u); turn('stock',PV,AX,e*EMAX); move('bar',(0,1.45,0))
        n=[0,-1.95,MZ]; move('nut',n); move('bolt0',(0,-1.8,MZ-.1))
        shot('all%d'%b,['base','bframe',f'board{b}','cart','wheelsL','wheelsR','cheek','wl','bowB','bowT','bowP','bowR','skL','skR','capL','capR','armL','armR','rods','bar','stock','nut','bolt0']); sys.exit()
    for k in('base','bframe','board0','board1','board2','board3','board4','cart','wheelsL','wheelsR','cheek','bowB','bowT','bowP','bowR','rods','bar','nut','bolt0','bolt1','bolt2','bolt3'): shot(k,[k])
    for i in range(NA):
        arms(i/(NA-1)); shot(f'armL_{i:02d}',['armL']); shot(f'armR_{i:02d}',['armR'])
    for i in range(NE): turn('stock',PV,AX,EMAX*i/(NE-1)); shot(f'stock_{i}',['stock'])
    for i in range(NW): clear('wl'); windlass('wl',rad(15*i)); shot(f'wl_{i}',['wl'])
    for i in range(NT):
        for s,n in((-1,'L'),(1,'R')): clear('sk'+n); clear('cap'+n); skein('sk'+n,s,TMAX*i/(NT-1)); cap('cap'+n,s,TMAX*i/(NT-1)); shot(f'sk{n}_{i}',['sk'+n]); shot(f'cap{n}_{i}',['cap'+n])
