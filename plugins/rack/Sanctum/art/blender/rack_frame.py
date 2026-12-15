"""Sanctum's rack frame in Blender (0.11.0, Kristoff: a 3D rack, not the flat look): walnut cheeks, a brass top rail with tapped holes and an engraving slot,
a leather well behind the bays, an iron footer plate. 1 BU = 1 point of the 1402 x 608 window; y down is -y.
Run: python3.13 (with bpy) rack_frame.py out.png   (env SC=2 SPP=64, about 2 minutes on 4 cores), then flatten it onto the
Rite background 0x120d0f and save Assets/rack_frame.jpg at quality 92 (the window draws it under the bays, SanctumEditor.cpp Window::paint)."""
import bpy, math, sys, os
W, H = 1402, 608
SCALE = float(os.environ.get("SC", 2)); SPP = int(os.environ.get("SPP", 64)); OUT = sys.argv[-1]
BAYL, PITCH, BW = 34, 223, 219

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = SPP
sc.cycles.use_denoising = True; sc.cycles.use_adaptive_sampling = True
sc.render.resolution_x, sc.render.resolution_y = int(W * SCALE), int(H * SCALE)
sc.render.film_transparent = True; sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"
cam = bpy.data.cameras.new("cam"); cam.type = "ORTHO"; cam.ortho_scale = W; cam.clip_end = 3000
co = bpy.data.objects.new("cam", cam); co.location = (W / 2, -H / 2, 800); sc.collection.objects.link(co); sc.camera = co

def nodes(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree
    b = nt.nodes["Principled BSDF"]; return m, nt, b

def walnut():
    m, nt, b = nodes("walnut")
    tc = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1.6, 0.05, 1.6)
    nz = nt.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 0.6; nz.inputs["Detail"].default_value = 6
    wv = nt.nodes.new("ShaderNodeTexWave"); wv.wave_type = "BANDS"; wv.bands_direction = "X"; wv.inputs["Scale"].default_value = 0.55
    wv.inputs["Distortion"].default_value = 9; wv.inputs["Detail"].default_value = 4; wv.inputs["Detail Scale"].default_value = 1.5
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"]); nt.links.new(mp.outputs["Vector"], wv.inputs["Vector"])
    cr = nt.nodes.new("ShaderNodeValToRGB"); e = cr.color_ramp.elements
    e[0].position, e[0].color = 0.2, (0.022, 0.010, 0.005, 1); e[1].position, e[1].color = 0.8, (0.20, 0.095, 0.040, 1)
    nt.links.new(wv.outputs["Fac"], cr.inputs["Fac"]); nt.links.new(cr.outputs["Color"], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.42; b.inputs["Coat Weight"].default_value = 0.55; b.inputs["Coat Roughness"].default_value = 0.18
    bm = nt.nodes.new("ShaderNodeBump"); bm.inputs["Strength"].default_value = 0.08
    nt.links.new(wv.outputs["Fac"], bm.inputs["Height"]); nt.links.new(bm.outputs["Normal"], b.inputs["Normal"])
    return m

def metal(name, col, rough, brush_x=True, scratch=0.15):
    m, nt, b = nodes(name)
    b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Metallic"].default_value = 1.0
    tc = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (0.01, 3.0, 3.0) if brush_x else (3.0, 0.01, 3.0)
    nz = nt.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 4; nz.inputs["Detail"].default_value = 10
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"]); nt.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
    mr = nt.nodes.new("ShaderNodeMapRange"); mr.inputs["To Min"].default_value = rough - scratch; mr.inputs["To Max"].default_value = rough + scratch
    nt.links.new(nz.outputs["Fac"], mr.inputs["Value"]); nt.links.new(mr.outputs["Result"], b.inputs["Roughness"])
    # tarnish: a slow darkening in the low spots
    n2 = nt.nodes.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 0.02; n2.inputs["Detail"].default_value = 3
    nt.links.new(tc.outputs["Object"], n2.inputs["Vector"])
    mx = nt.nodes.new("ShaderNodeMix"); mx.data_type = "RGBA"; mx.inputs["A"].default_value = (*col, 1); mx.inputs["B"].default_value = (col[0] * 0.45, col[1] * 0.42, col[2] * 0.4, 1)
    nt.links.new(n2.outputs["Fac"], mx.inputs["Factor"]); nt.links.new(mx.outputs["Result"], b.inputs["Base Color"])
    return m

def leather():
    m, nt, b = nodes("leather")
    b.inputs["Base Color"].default_value = (0.010, 0.0075, 0.007, 1); b.inputs["Roughness"].default_value = 0.88
    vo = nt.nodes.new("ShaderNodeTexVoronoi"); vo.inputs["Scale"].default_value = 0.35
    bm = nt.nodes.new("ShaderNodeBump"); bm.inputs["Strength"].default_value = 0.25
    nt.links.new(vo.outputs["Distance"], bm.inputs["Height"]); nt.links.new(bm.outputs["Normal"], b.inputs["Normal"])
    return m

def flat(name, col, rough=0.8):
    m, nt, b = nodes(name); b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Roughness"].default_value = rough; return m

WAL, BRASS, IRON, LEA, HOLE = walnut(), metal("brass", (0.50, 0.34, 0.14), 0.34), metal("iron", (0.10, 0.092, 0.085), 0.42), leather(), flat("hole", (0.004, 0.003, 0.003), 0.9)

def box(name, x0, y0, x1, y1, z0, z1, mat, bevel=0.0, seg=6):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.active_object; o.name = name
    o.scale = (x1 - x0, y1 - y0, z1 - z0); o.location = ((x0 + x1) / 2, -(y0 + y1) / 2, (z0 + z1) / 2)
    bpy.ops.object.transform_apply(scale=True)
    if bevel > 0:
        md = o.modifiers.new("bev", "BEVEL"); md.width = bevel; md.segments = seg; md.limit_method = "ANGLE"
    o.data.materials.append(mat); bpy.ops.object.shade_smooth()
    return o

def cyl(x, y, r, z0, z1, mat=None, verts=40):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=z1 - z0, location=(x, -y, (z0 + z1) / 2))
    o = bpy.context.active_object
    if mat: o.data.materials.append(mat)
    return o

def cut(target, tool):
    md = target.modifiers.new("cut", "BOOLEAN"); md.operation = "DIFFERENCE"; md.object = tool; md.solver = "EXACT"
    tool.hide_render = True; tool.hide_viewport = True

# the well behind the bays, and the two mounting rails that show in the gaps
box("well", 20, 14, W - 20, 574, -40, -30, LEA)
box("rail_hi", 26, 52, W - 26, 60, -30, -24, IRON, 1.0, 3)
box("rail_lo", 26, 550, W - 26, 566, -30, -24, IRON, 1.0, 3)
for i in range(6):   # the gaps between bays: a strip of the back rail's tapped holes
    for gx in (BAYL + i * PITCH - 2, BAYL + i * PITCH + BW + 2):
        if 26 < gx < W - 26:
            cyl(gx, 556, 1.4, -24.5, -23.5, HOLE, 16)
# cheeks: walnut, a big round-over on the front edges
for x0 in (0, W - 26):
    c = box("cheek", x0, 0, x0 + 26, H, -40, 16, WAL, 9.0, 10)
    for yy in (12, H - 12):   # brass slotted screws into the wood
        s = cyl(x0 + 13, yy, 4.2, 15, 17.5, BRASS, 48)
        md = s.modifiers.new("bev", "BEVEL"); md.width = 1.4; md.segments = 5
        sl = box("slot", x0 + 13 - 3.6, yy - 0.55, x0 + 13 + 3.6, yy + 0.55, 16.2, 19, HOLE); sl.rotation_euler[2] = math.radians(35 if x0 == 0 else -20)
        cut(s, sl)
        bpy.context.view_layer.objects.active = s; bpy.ops.object.shade_smooth()
# the top rail: brass, rounded over, an engraving slot in the middle, tapped holes over each bay's screws
rail = box("rail", 26, 0, W - 26, 20, -30, 6, BRASS, 5.0, 8)
slot = box("slot", W / 2 - 330, 4.5, W / 2 + 330, 15.5, 4.6, 12, HOLE)
cut(rail, slot)
inlay = box("inlay", W / 2 - 330, 4.5, W / 2 + 330, 15.5, 3.6, 4.8, IRON)   # the slot's floor, dark iron for the gold text
for i in range(6):
    for hx in (14, BW - 14):
        cx = BAYL + i * PITCH + hx
        if abs(cx - W / 2) < 336: continue
        h = cyl(cx, 10, 2.6, -2, 12, None, 32); cut(rail, h)
        ch = bpy.data.meshes.new("cs"); bpy.ops.mesh.primitive_cone_add(vertices=40, radius1=2.6, radius2=4.4, depth=2.0, location=(cx, -10, 5.6))
        cut(rail, bpy.context.active_object)
        cyl(cx, 10, 2.7, -4, -1, HOLE, 24)   # the dark bottom of the hole
# the footer plate: iron, bevelled, raised a little from the well
foot = box("foot", 26, 562, W - 26, H, -30, 2, IRON, 2.5, 5)
box("foot_lip", 26, 558, W - 26, 563, -30, 3.5, BRASS, 1.6, 4)

# light: a large soft key from the top left front, a dim fill from the right, a studio world for the metal
def area(name, loc, size, energy, aim, col=(1.0, 0.93, 0.82)):
    l = bpy.data.lights.new(name, "AREA"); l.size = size; l.energy = energy; l.color = col
    o = bpy.data.objects.new(name, l); o.location = loc; sc.collection.objects.link(o)
    d = (aim[0] - loc[0], aim[1] - loc[1], aim[2] - loc[2])
    o.rotation_euler = (math.atan2(math.hypot(d[0], d[1]), -d[2]) * 1.0, 0, math.atan2(d[1], d[0]) + math.pi / 2)
    return o
area("key", (-300, 500, 520), 700, 7.0e6, (W * 0.5, -H * 0.5, 0))
area("fill", (W * 1.1, -H * 1.4, 500), 700, 2.0e6, (W * 0.5, -H * 0.5, 0), (0.85, 0.9, 1.0))
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
bg = w.node_tree.nodes["Background"]; bg.inputs["Strength"].default_value = 0.35
env = w.node_tree.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(os.path.join(bpy.utils.system_resource("DATAFILES"), "studiolights", "world", "interior.exr"))
w.node_tree.links.new(env.outputs["Color"], bg.inputs["Color"])
sc.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("wrote", OUT)
