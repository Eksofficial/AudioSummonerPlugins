# Deadfall's machine in Blender (bpy 5.x). python3 -I machine.py <outdir> [part ...]   Renders every moving part as its own flat layer.
import bpy, math, sys, os, json
from mathutils import Vector, Matrix
OUT=sys.argv[1]; ONLY=sys.argv[2:]; os.makedirs(OUT,exist_ok=True)
PX=106; W,H=1200,1190; EL=math.radians(30); YAW=math.radians(13); CZ=2.80  # pixels per unit at 2x; centre height on screen
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; col=sc.collection
PAL=dict(stone=(0x6a,0x62,0x86),stone2=(0x58,0x50,0x74),deck=(0x4a,0x43,0x63),groove=(0x1d,0x18,0x2b),bone=(0xf0,0xe4,0xc8),ink=(0x9c,0x3f,0x5e),wood=(0x9c,0x62,0x3e),wood2=(0x84,0x50,0x33),iron=(0x54,0x5a,0x70),dark=(0x38,0x3b,0x4e),verd=(0x4f,0xb8,0xa0),verd2=(0x3a,0x92,0x82),gold=(0xe2,0xb8,0x62),tip=(0xd9,0xdc,0xff),ember=(0xff,0x7a,0x3c),bronze=(0xd9,0x9a,0x4a),glass=(0xa9,0xe6,0xf2),water=(0x2f,0x6f,0xa8),foam=(0xbf,0xe4,0xf2),slab=(0x8f,0x88,0xa6),steel=(0xcf,0xd4,0xe6))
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
# ---- tower
DECK=1.6
for c,(z0,z1) in enumerate(((0,.52),(.56,1.06),(1.1,1.42))):
    for i in range(24): a=rad(15*i+7.5*(c%2)); wedge('base',4.4,5.0 if c<2 else 5.08,a+.012,a+rad(15)-.012,z0,z1,'stone' if (i*7+c*5)%5 else 'stone2',5)
disc('base',4.965,0.02,1.43,'groove',120); wedge('base',0,5.12,0,2*math.pi,1.44,DECK,'deck',120)
wedge('base',4.12,4.26,0,2*math.pi,DECK,DECK+.09,'gold',140); wedge('base',2.86,3.0,0,2*math.pi,DECK,DECK+.09,'gold',120); wedge('base',3.0,4.12,0,2*math.pi,DECK,DECK+.02,'groove',140)
wedge('base',1.42,1.62,0,2*math.pi,DECK,DECK+.1,'iron',72); disc('base',1.42,DECK,DECK+.01,'groove')
for i in range(6): a=rad(118+24.8*i); wedge('base',4.42,5.08,a-rad(7.6),a+rad(7.6),DECK,DECK+.95,'stone',1); wedge('base',4.36,5.14,a-rad(8.3),a+rad(8.3),DECK+.95,DECK+1.12,'stone2',1)
KA=[]
# ---- frame (yawed)
FX=2.62;TOP=8.85
def leg(part,x,y): beam(part,(x,y*1.12,DECK+.02),(x,y*.14,TOP-.1),.38,.38,'wood'); beam(part,(x,y*1.36,DECK),(x,y*.86,DECK+.16),.62,.16,'iron')
for x in(-FX,FX): leg('frameB',x,1); leg('frameF',x,-1); beam('frameF',(x,-.86,3.0),(x,.86,3.0),.26,.26,'wood2'); beam('frameB',(x,-.5,6.4),(x,.5,6.4),.24,.24,'wood2')
beam('frameF',(-FX-.75,0,TOP),(FX+.75,0,TOP),.52,.5,'wood')
for x in(-FX-.45,FX+.45,-.62,.62): beam('frameF',(x-.09,0,TOP),(x+.09,0,TOP),.6,.58,'iron')
for x in(-1,1): beam('frameF',(x*FX,0,7.55),(x*1.25,0,TOP-.25),.24,.24,'wood2')
# ---- electromagnet crown
CB=7.25 # its face
lathe('crown',[(.9,0),(.9,.16),(.34,.17),(.34,.18)],'iron',56,z=CB); lathe('crown',[(.95,0),(.95,.14)],'iron',56,z=CB+1.0); lathe('crown',[(.24,0),(.24,.5)],'dark',32,z=CB+1.14)
for i in range(7): tube('crown',[(.70*math.cos(q*math.pi/24),.70*math.sin(q*math.pi/24),CB+.22+.115*i) for q in range(48)],.075,'gold',10,True)
disc('crown',.68,CB+.16,CB+1.0,'dark',48)
lathe('crown',[(.64,-.30),(.66,-.28),(.66,-.02)],'gold',40,z=CB)
# ---- weight: drawn with its top eye at WZ
WT=4.75
def cup(a,b,z,r0=.66,h=.30,m='gold'): # the seat the spring stands in: back half behind the spring, front half over it
    disc(a,r0-.04,z,z+.05,m,40); wedge(a,r0-.10,r0,rad(90),rad(270),z,z+h,m,30); wedge(b,r0-.10,r0,rad(-90),rad(90),z,z+h,m,30)
    for q in (-52,0,52): s_,c_=ang(rad(q)); disc(b,.055,z+h*.42,z+h*.62,'iron',10,r0*s_,r0*c_)
def weight(part,z,s,h,n=8,m='verd',band='gold'):
    lathe(part,[(.60*s,0),(1.0*s,.26*h),(1.0*s,.98*h),(.66*s,1.24*h),(.62*s,1.26*h)],m,n,z=z,smooth=False)
    if band: lathe(part,[(1.05*s,.84*h),(1.05*s,.98*h)],band,n,z=z,smooth=False)
WH=1.78; WZ=WT-WH-.18; WTOP=WZ+1.70
weight('weight0',WZ,1,1.35); cup('weight0','cupF',WTOP)
# bronze bell, long bone, glass
lathe('weight1',[(1.10,0),(1.12,.10),(.98,.26),(.80,.70),(.70,1.15),(.56,1.48),(.40,1.62),(.40,1.70)],'bronze',40,z=WZ); lathe('weight1',[(.845,.62),(.835,.72)],'gold',40,z=WZ); lathe('weight1',[(1.03,.20),(1.0,.27)],'gold',40,z=WZ); lathe('weight1',[(.02,-.26),(.20,-.18),(.22,0),(.1,.1)],'iron',20,z=WZ); cup('weight1','_x',WTOP)
lathe('weight2',[(.30,.42),(.27,.85),(.31,1.30)],'bone',14,z=WZ)
for sx in(-1,1):
    lathe('weight2',[(.05,0),(.34,.10),(.45,.30),(.38,.52),(.12,.62)],'bone',16,x=.33*sx,z=WZ); lathe('weight2',[(.12,0),(.36,.12),(.42,.30),(.30,.46),(.1,.52)],'bone',16,x=.29*sx,z=WZ+1.17)
lathe('weight2',[(.36,.80),(.36,.94)],'gold',20,z=WZ); cup('weight2','_x',WTOP)
lathe('weight3',[(.06,0),(.92,.72),(.86,1.12),(.50,1.62),(.50,1.68)],'glass',7,z=WZ,smooth=False); lathe('weight3',[(.955,.70),(.93,.82)],'gold',7,z=WZ,smooth=False); cup('weight3','_x',WTOP)
SM=.70; weight('small',WTOP-1.26*.55-.0,.86,.55); 
tube('link',[(.34*math.cos(2*math.pi*3.5*i/70),.34*math.sin(2*math.pi*3.5*i/70),WTOP-1.26*.55-.34+.40*i/70) for i in range(71)],.06,'steel',8)
# rune on the face toward the viewer
def rune(part,z,k):
    y=-.945; 
    for a,b in(((-.24,0),(-.24,.42)),((.24,0),(.24,.42)),((-.24,.42),(.24,0)),((-.24,0),(.24,.42))): 
        A=Vector((a[0]*k,y,z+a[1]*k));B=Vector((b[0]*k,y,z+b[1]*k)); d=(B-A).normalized(); s=Vector((d.z,0,-d.x))*.027*k*1.3; add(part,[A-s,A+s,B+s,B-s],[(0,1,2,3)],'ember',True)
rune('weight0',WZ+.46,1.35)
# ---- horseshoe brakes: open toward the weight, on threaded rods
def shoe(part,sg):
    X0=1.16; z=3.80; R,r=.68,.34; pts=[]; n=16; y0,y1=-.17,.17
    prof=[(X0,z+R),(X0+.42,z+R)]+[(X0+.42+R*math.sin(math.pi*i/n),z+R*math.cos(math.pi*i/n)) for i in range(1,n)]+[(X0+.42,z-R),(X0,z-R)]
    inn=[(X0,z+r),(X0+.42,z+r)]+[(X0+.42+r*math.sin(math.pi*i/n),z+r*math.cos(math.pi*i/n)) for i in range(1,n)]+[(X0+.42,z-r),(X0,z-r)]
    k=len(prof); v=[]; 
    for y in(y0,y1): v+=[RY@Vector((sg*a,y,b)) for a,b in prof]+[RY@Vector((sg*a,y,b)) for a,b in inn]
    f=[]
    for i in range(k-1): f+=[(i,i+1,k+i+1,k+i),(2*k+i,2*k+i+1,3*k+i+1,3*k+i),(i,i+1,2*k+i+1,2*k+i),(k+i,k+i+1,3*k+i+1,3*k+i)]
    f+=[(0,k,3*k,2*k),(k-1,2*k-1,4*k-1,3*k-1)]; add(part,v,f,'iron')
    for q in(1,-1): beam(part,(sg*(X0-.02),0,z+q*.51),(sg*(X0+.30),0,z+q*.51),.42,.40,'tip')
    cyl(part,(sg*(X0+1.08),0,z),(sg*(X0+2.6),0,z),.09,'steel',12)
    cyl(part,(sg*(X0+2.55),0,z),(sg*(X0+2.68),0,z),.34,'gold',20)
shoe('brakeL',-1); shoe('brakeR',1)
beam('frameF',(-FX-.0,-.24,3.80),(-FX-.0,.24,3.80),.46,.5,'dark'); beam('frameF',(FX,-.24,3.80),(FX,.24,3.80),.46,.5,'dark')
# ---- hammer: pivots on the left trestle; angle 0 = touching the weight's shoulder
HP=Vector((-3.35,0,5.45)); HT=Vector((-.86,0,4.60))
cyl('frameF',(-FX-.1,0,HP.z),(-3.6,0,HP.z),.13,'gold',20) ; beam('frameB',(-FX,0,HP.z-.0),(-3.3,0,HP.z-.8),.2,.2,'wood2')
d=(HT-HP); beam('hammer',HP-d*.22,HP+d*.93,.30,.28,'wood'); beam('hammer',HP-d*.30,HP-d*.12,.44,.42,'dark')
for part in('hammer',): 
    u=d.normalized(); nrm=Vector((-u.z,0,u.x)); nrm=nrm if nrm.z>0 else -nrm; c=HP+d*.97; beam(part,c+nrm*.92,c+nrm*.10,.74,.66,'iron'); beam(part,c+nrm*.16,c-nrm*.02,.84,.76,'tip'); cyl(part,HP+Vector((0,-.24,0)),HP+Vector((0,.24,0)),.2,'gold',20)
# ---- growl ring magnet, two halves round the weight
for i in range(12): a=rad(30*i); pt='ringF' if math.cos(a+rad(15))>0 else 'ringB'; wedge(pt,1.34,1.72,a+.02,a+rad(30)-.02,DECK+.12,DECK+.46,'tip' if i%2 else 'iron',5)
# ---- slab on its lift
FZ=DECK+.32
for g in range(4): lathe(f'slab{g}',[(1.24,-1.9),(1.24,-.34),(1.36,-.33)],'slab' if g!=3 else 'wood',9 if g==0 else 40,z=FZ,smooth=g>0)
lathe('slab0',[(1.38,-.33),(1.38,-.06),(1.30,0)],'slab',9,z=FZ,smooth=False)
wedge('slab1',1.18,1.38,0,2*math.pi,FZ-.33,FZ+.06,'slab',60); disc('slab1',1.19,FZ-.3,FZ-.04,'water',50)
for q in(.45,.85): wedge('slab1',q,q+.045,rad(20),rad(300),FZ-.04,FZ-.035,'foam',50)
disc('slab2',1.38,FZ-.33,FZ,'iron',60); wedge('slab2',1.12,1.18,0,2*math.pi,FZ,FZ+.02,'dark',60)
for i in range(12): disc('slab2',.065,FZ,FZ+.05,'steel',10,1.27*math.cos(i*math.pi/6),1.27*math.sin(i*math.pi/6))
disc('slab3',1.32,FZ-.33,FZ,'bone',60); wedge('slab3',1.26,1.40,0,2*math.pi,FZ-.16,FZ-.02,'ink',60)
for i in range(16): a=2*math.pi*i/16; tube('slab3',[(1.41*math.cos(a),1.41*math.sin(a),FZ-.06),(1.38*math.cos(a+.2),1.38*math.sin(a+.2),FZ-.42),(1.41*math.cos(a+.39),1.41*math.sin(a+.39),FZ-.06)],.03,'steel',6)
# ---- keys
KEYS=[]; 
whites=[0,2,4,5,7,9,11,12]
for i,n in enumerate(whites):
    a=rad(-80.5+23*i); wedge(f'key{n}',4.40,4.95,a-rad(7.6),a+rad(7.6),DECK-.55,DECK+.66,'bone',1); KEYS.append((n,math.degrees(a),0))
for w,n in((0,1),(1,3),(3,6),(4,8),(5,10)):
    a=rad(-80.5+23*w+11.5); wedge(f'key{n}',4.46,4.95,a-rad(2.8),a+rad(2.8),DECK-.55,DECK+.42,'ink',1); KEYS.append((n,math.degrees(a),1))
def spring(L):
    for o in P.pop('spring',[]): bpy.data.objects.remove(o)
    T=8.0;n=int(T*28); z=lambda q:(lambda a:a)(.028*min(q/.11,1)+.944*min(1,max(0,(q-.11)/.78))+.028*max(0,(q-.89)/.11)); tube('spring',[(.52*math.cos(2*math.pi*T*i/n),.52*math.sin(2*math.pi*T*i/n),CB-.09-L*z(i/n)) for i in range(n+1)],.08,'steel',9)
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
if __name__=='__main__':
    REST=CB-.09-WTOP-.09; spring(REST); json.dump(dict(px=PX,w=W,h=H,cz=CZ,el=30,yaw=13,keys=KEYS,deck=DECK,cb=CB,wt=WTOP,wz=WZ,low=FZ,rest=REST),open(OUT+'/geo.json','w'))
    if ONLY and ONLY[0]=='all':
        w,g=ONLY[1:3]; ONLY=[]; shot('all'+w+g,[k for k in P if k[0]!='_' and not k.startswith(('weight','slab','small','link'))]+['weight'+w,'slab'+g]); sys.exit()
    for k in('base','frameB','frameF','crown','weight0','weight1','weight2','weight3','cupF','small','link','brakeL','brakeR'): shot(k,[k])
    for i in range(19):
        q=rad(-80)*i/18; M=Matrix.Translation(HP)@Matrix.Rotation(q,4,'Y')@Matrix.Translation(-HP)
        for o in P['hammer']: o.matrix_world=RY@M@RY.inverted()
        shot(f'hammer_{i:02d}',['hammer'])
    for i in range(9): z=1.02*i/8; move('ringF',(0,0,z)); move('ringB',(0,0,z)); shot(f'ringF_{i:02d}',['ringF']); shot(f'ringB_{i:02d}',['ringB'])
    for g in range(4):
        for i in range(9): move(f'slab{g}',(0,0,(WZ-FZ)*i/8)); shot(f'slab{g}_{i:02d}',[f'slab{g}'],['base'])
    for n,a,b in KEYS:
        for j in range(3): move(f'key{n}',(0,0,-.17*j)); shot(f'key{n:02d}_{j}',[f'key{n}'],['base'])
    for i in range(37): spring(.30+4.0*i/36); shot(f'spring_{i:02d}',['spring'])
