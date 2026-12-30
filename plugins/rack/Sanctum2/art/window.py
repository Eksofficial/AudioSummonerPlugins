"""Sanctum 2's window in Blender: the case, the frames, the dials, the keys. 1 BU = 1 point of the window (geom.py), y down is -y.
python3 -I window.py OUT_DIR [what] with SC (scale, 2) and SPP. what: base, lit (every light on), knob (the fluted cap in 9 steps), parts, all."""
import bpy, math, sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import geom as G
SC = float(os.environ.get("SC", 2)); SPP = int(os.environ.get("SPP", 64)); OUT = sys.argv[1]; WHAT = sys.argv[2] if len(sys.argv) > 2 else "all"
W, H = G.W, G.H
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = SPP
sc.cycles.use_denoising = True; sc.cycles.use_adaptive_sampling = True; sc.cycles.adaptive_threshold = 0.02
sc.cycles.sample_clamp_indirect = 4; sc.cycles.max_bounces = 6; sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False
sc.render.resolution_x, sc.render.resolution_y = int(W * SC), int(H * SC)
sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"
sc.view_settings.exposure = 0.3
sc.render.image_settings.file_format = "PNG"
cam = bpy.data.cameras.new("cam"); cam.type = "ORTHO"; cam.ortho_scale = W; cam.clip_end = 4000
co = bpy.data.objects.new("cam", cam); co.location = (W / 2, -H / 2, 900); sc.collection.objects.link(co); sc.camera = co

# ---------------------------------------------------------------- materials
def nodes(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree
    return m, nt, nt.nodes["Principled BSDF"]

def metal(name, col, rough, dirt=0.75, grain=0.25, bump=0.0, bscale=0.12, edge=None, metallic=1.0, tone=0.38):
    """A worn metal: slow tarnish, a fine grain in the roughness, dirt in the corners (ambient occlusion), bright worn edges (pointiness)."""
    m, nt, b = nodes(name); N, K = nt.nodes, nt.links
    b.inputs["Metallic"].default_value = metallic
    tc = N.new("ShaderNodeTexCoord"); geo = N.new("ShaderNodeNewGeometry")
    n1 = N.new("ShaderNodeTexNoise"); n1.inputs["Scale"].default_value = 0.026; n1.inputs["Detail"].default_value = 8; n1.inputs["Roughness"].default_value = 0.72
    n2 = N.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 0.5; n2.inputs["Detail"].default_value = 6
    for n in (n1, n2): K.new(geo.outputs["Position"], n.inputs["Vector"])
    cr = N.new("ShaderNodeValToRGB"); e = cr.color_ramp.elements
    e[0].position, e[0].color = 0.34, (col[0] * tone, col[1] * tone * .96, col[2] * tone * .96, 1); e[1].position, e[1].color = 0.68, (*col, 1)
    K.new(n1.outputs["Fac"], cr.inputs["Fac"])
    last = cr.outputs["Color"]
    if edge:
        pr = N.new("ShaderNodeMapRange"); pr.inputs["From Min"].default_value = 0.52; pr.inputs["From Max"].default_value = 0.60
        K.new(geo.outputs["Pointiness"], pr.inputs["Value"])
        mx = N.new("ShaderNodeMix"); mx.data_type = "RGBA"; K.new(pr.outputs["Result"], mx.inputs["Factor"]); K.new(last, mx.inputs[6]); mx.inputs[7].default_value = (*edge, 1)
        last = mx.outputs[2]
    ao = N.new("ShaderNodeAmbientOcclusion"); ao.inputs["Distance"].default_value = 9; ao.samples = 6
    ar = N.new("ShaderNodeMapRange"); ar.inputs["From Min"].default_value = 0.35; ar.inputs["From Max"].default_value = 0.95; ar.inputs["To Min"].default_value = 1.0 - dirt; ar.inputs["To Max"].default_value = 1.0
    K.new(ao.outputs["AO"], ar.inputs["Value"])
    mu = N.new("ShaderNodeMix"); mu.data_type = "RGBA"; mu.blend_type = "MULTIPLY"; mu.inputs["Factor"].default_value = 1.0
    K.new(last, mu.inputs[6]); K.new(ar.outputs["Result"], mu.inputs[7]); K.new(mu.outputs[2], b.inputs["Base Color"])
    mr = N.new("ShaderNodeMapRange"); mr.inputs["To Min"].default_value = max(0.05, rough - grain * 0.5); mr.inputs["To Max"].default_value = min(1.0, rough + grain * 0.5)
    K.new(n2.outputs["Fac"], mr.inputs["Value"]); K.new(mr.outputs["Result"], b.inputs["Roughness"])
    if bump > 0:
        n3 = N.new("ShaderNodeTexNoise"); n3.inputs["Scale"].default_value = bscale; n3.inputs["Detail"].default_value = 5; K.new(geo.outputs["Position"], n3.inputs["Vector"])
        bm = N.new("ShaderNodeBump"); bm.inputs["Strength"].default_value = bump; bm.inputs["Distance"].default_value = 2.0
        K.new(n3.outputs["Fac"], bm.inputs["Height"]); K.new(bm.outputs["Normal"], b.inputs["Normal"])
    return m

def leather():
    m, nt, b = nodes("leather"); N, K = nt.nodes, nt.links
    b.inputs["Base Color"].default_value = (0.012, 0.011, 0.016, 1); b.inputs["Roughness"].default_value = 0.72
    geo = N.new("ShaderNodeNewGeometry"); vo = N.new("ShaderNodeTexVoronoi"); vo.inputs["Scale"].default_value = 0.33; K.new(geo.outputs["Position"], vo.inputs["Vector"])
    bm = N.new("ShaderNodeBump"); bm.inputs["Strength"].default_value = 0.45; bm.inputs["Distance"].default_value = 1.2
    K.new(vo.outputs["Distance"], bm.inputs["Height"]); K.new(bm.outputs["Normal"], b.inputs["Normal"]); return m

def plain(name, col, rough=0.6, metallic=0.0, coat=0.0):
    m, nt, b = nodes(name); b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metallic
    b.inputs["Coat Weight"].default_value = coat; b.inputs["Coat Roughness"].default_value = 0.12; return m

LIGHTS = []        # (bsdf, strength when lit)
def lamp(name, base, col, strength, rough=0.25, coat=0.6):
    m, nt, b = nodes(name); b.inputs["Base Color"].default_value = (*base, 1); b.inputs["Roughness"].default_value = rough
    b.inputs["Coat Weight"].default_value = coat; b.inputs["Coat Roughness"].default_value = 0.1
    b.inputs["Emission Color"].default_value = (*col, 1); b.inputs["Emission Strength"].default_value = 0
    LIGHTS.append((b, strength)); return m
def lights(on):
    for b, s in LIGHTS: b.inputs["Emission Strength"].default_value = s if on else 0.0

BRASS = metal("brass", (0.56, 0.36, 0.13), 0.33, edge=(0.95, 0.70, 0.34))
BRASS2 = metal("brass_dark", (0.34, 0.21, 0.08), 0.42, edge=(0.74, 0.50, 0.22))
CASE = metal("case", (0.020, 0.021, 0.030), 0.55, dirt=0.6, bump=0.5, bscale=0.14, metallic=0.3)
PLATE = metal("plate", (0.030, 0.044, 0.062), 0.42, dirt=0.75, bump=0.35, bscale=0.22, metallic=0.4, tone=0.62)
IRON = metal("iron", (0.085, 0.080, 0.080), 0.36, edge=(0.34, 0.31, 0.29))
CAP = metal("cap", (0.030, 0.030, 0.036), 0.34, dirt=0.4, edge=(0.13, 0.12, 0.13), metallic=0.35)
LEATHER, HOLE = leather(), plain("hole", (0.004, 0.003, 0.004), 0.9)
GLASS = plain("screen", (0.006, 0.006, 0.010), 0.16, coat=1.0)
RING = lamp("ring", (0.035, 0.014, 0.010), (1.0, 0.075, 0.006), 0.95)
LINE = lamp("line", (0.05, 0.020, 0.013), (1.0, 0.075, 0.006), 0.9)
KEY = lamp("key", (0.040, 0.042, 0.052), (1.0, 0.60, 0.29), 0.50, rough=0.42, coat=0.35)
GEM = lamp("gem", (0.16, 0.014, 0.008), (1.0, 0.06, 0.008), 0.8, rough=0.08, coat=1.0)

# ---------------------------------------------------------------- shapes
def link(o, mat=None):
    sc.collection.objects.link(o)
    if mat: o.data.materials.append(mat)
    return o
def octo(x, y, w, h, c):
    return [(x + c, y), (x + w - c, y), (x + w, y + c), (x + w, y + h - c), (x + w - c, y + h), (x + c, y + h), (x, y + h - c), (x, y + c)]
def prism(name, pts, z0, z1, mat, bevel=0.0, seg=4):
    n = len(pts); v = [(px, -py, z) for z in (z0, z1) for px, py in pts]
    f = [tuple(range(n))[::1], tuple(range(2 * n - 1, n - 1, -1))] + [(i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)]
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); me.validate(); me.update()
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    o = link(bpy.data.objects.new(name, me), mat)
    if bevel > 0:
        md = o.modifiers.new("b", "BEVEL"); md.width = bevel; md.segments = seg; md.limit_method = "ANGLE"
        me.shade_smooth(); wn = o.modifiers.new("wn", "WEIGHTED_NORMAL"); wn.keep_sharp = False
    return o
def moulding(name, pts, profile, z, mat):
    """A profile [(across, up)] swept round a closed path with mitred corners. across > 0 is outwards."""
    n = len(pts); v = []; f = []; P = [(px, -py) for px, py in pts]
    for i in range(n):
        a, b, c = P[i - 1], P[i], P[(i + 1) % n]
        d1 = (b[0] - a[0], b[1] - a[1]); d2 = (c[0] - b[0], c[1] - b[1]); l1 = math.hypot(*d1); l2 = math.hypot(*d2)
        n1 = (-d1[1] / l1, d1[0] / l1); n2 = (-d2[1] / l2, d2[0] / l2)      # clockwise on screen (y flipped): the left normal points outwards
        bx, by = n1[0] + n2[0], n1[1] + n2[1]; k = 2.0 / (bx * bx + by * by)
        for ac, up in profile: v.append((b[0] + bx * k * ac, b[1] + by * k * ac, z + up))
    m = len(profile)
    for i in range(n):
        for j in range(m - 1): f.append((i * m + j, i * m + j + 1, ((i + 1) % n) * m + j + 1, ((i + 1) % n) * m + j))
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); me.update()
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    if sum(p.normal.z for p in me.polygons) < 0: me.flip_normals()
    o = link(bpy.data.objects.new(name, me), mat); me.shade_smooth()
    me.set_sharp_from_angle(angle=math.radians(28)); return o
def lathe(name, x, y, prof, mat, n=128, cap=True, flutes=0, depth=0.0, phase=0.0, flute_from=0, flute_to=0):
    """[(r, z)] turned round (x, y). flutes: scallops cut in the rings between flute_from and flute_to."""
    v = []; f = []
    for j, (r, z) in enumerate(prof):
        for i in range(n):
            a = 2 * math.pi * i / n; rr = r
            if flutes and flute_from <= j <= flute_to: rr = r - depth * (0.5 - 0.5 * math.cos(flutes * (a - phase))) ** 1.6
            v.append((x + rr * math.cos(a), -y + rr * math.sin(a), z))
    for j in range(len(prof) - 1):
        for i in range(n): f.append((j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i))
    if cap: f.append(tuple((len(prof) - 1) * n + i for i in range(n)))
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); me.update()
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    if sum(q.normal.z * q.area for q in me.polygons) < 0: me.flip_normals()
    o = link(bpy.data.objects.new(name, me), mat); me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(32)); return o
def arcband(name, x, y, r0, r1, z, a0, a1, mat, n=160, dome=1.0):
    """A band from angle a0 to a1 (clockwise degrees from the top), a little domed."""
    v = []; f = []; prof = [(r0, 0), (r0 + (r1 - r0) * 0.25, dome * 0.8), ((r0 + r1) / 2, dome), (r1 - (r1 - r0) * 0.25, dome * 0.8), (r1, 0)]; m = len(prof)
    for i in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * i / n)
        for r, up in prof: v.append((x + r * math.sin(a), -y + r * math.cos(a), z + up))
    for i in range(n):
        for j in range(m - 1): f.append((i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1))
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); me.update()
    if me.polygons[0].normal.z < 0: me.flip_normals()
    me.shade_smooth(); return link(bpy.data.objects.new(name, me), mat)
def screw(x, y, r=4.0, z=0.0, turn=30):
    lathe("screw_seat", x, y, [(r + 1.6, z + 0.1), (r + 1.2, z + 0.25), (r, z + 0.2)], HOLE, 40)
    lathe("screw", x, y, [(r, z - 1), (r, z + 0.6), (r * 0.82, z + 1.5), (r * 0.4, z + 1.9), (0.01, z + 2.0)], BRASS, 40)
    a = math.radians(turn); dx, dy = math.cos(a), math.sin(a); hw = 0.5
    pts = [(x + s * dx * r * 0.8 - t * dy * hw, y + s * dy * r * 0.8 + t * dx * hw) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    prism("slot", pts, z + 1.7, z + 2.15, HOLE)

# frame profiles: [(across, up)], from the inside out
FRAME = [(-7.0, 0.0), (-6.6, 2.2), (-5.6, 2.8), (-4.6, 2.2), (-4.2, 1.6), (-3.4, 1.8), (-1.6, 4.8), (0.2, 6.6), (2.0, 7.0), (3.6, 6.2), (4.6, 4.4), (5.0, 2.0), (5.4, -6.0)]
BIG = [(-13.0, -8.0), (-12.6, -1.5), (-11.6, -0.6), (-10.4, -1.2), (-10.0, -2.0), (-9.0, -1.8), (-6.6, 2.6), (-3.8, 5.8), (-1.2, 7.4), (1.4, 7.8), (3.8, 7.0), (5.4, 5.0), (6.0, 2.0), (6.4, -6.0)]
RIM = [(-1.0, 0.0), (-0.8, 1.0), (0.2, 1.7), (1.2, 1.5), (2.0, 0.6), (2.4, -0.5)]

# ---------------------------------------------------------------- the case
case = prism("case", [(-40, -40), (W + 40, -40), (W + 40, H + 40), (-40, H + 40)], -30, -6, CASE)
_m = G.MID; hole = prism("wellcut", octo(_m[0] + 9, _m[1] + 9, _m[2] - 18, _m[3] - 18, 21), -60, 20, HOLE); hole.hide_render = True
md = case.modifiers.new("cut", "BOOLEAN"); md.operation = "DIFFERENCE"; md.object = hole; md.solver = "EXACT"
moulding("outer", octo(9, 9, W - 18, H - 18, 26), [(-4.0, 0.0), (-3.4, 1.8), (-2.0, 3.6), (0, 4.6), (2.0, 4.2), (3.6, 2.6), (4.4, 0), (4.8, -3)], -6, BRASS2)
prism("headline", [(40, 76.2), (W - 40, 76.2), (W - 40, 77.8), (40, 77.8)], -6.5, -4.8, BRASS2, 0.5, 2)

def key(name, x, y, w, h):
    c = min(8.0, h * 0.22)
    prism(name + "_bed", octo(x - 1.5, y - 1.5, w + 3, h + 3, c + 0.6), KZ - 4, 0.4 + KZ, HOLE)
    moulding(name + "_rim", octo(x, y, w, h, c), RIM, KZ, BRASS)
    prism(name + "_cap", octo(x + 2.2, y + 2.2, w - 4.4, h - 4.4, c - 0.6), KZ - 2, KZ + 4.2, KEY, 2.1, 5)
KZ = -6
for k in ("bypass", "gear", "help", "prev", "preset", "next"): key(k, *G.KEYS[k])

# the mark: a brass diamond with a gem in it
lx, ly, lr = G.LOGO
def dia(x, y, r): return [(x, y - r), (x + r, y), (x, y + r), (x - r, y)]
moulding("logo1", dia(lx, ly, lr), [(-2.2, 0), (-1.8, 1.6), (0, 2.8), (1.6, 1.8), (2.2, -1)], -6, BRASS)
moulding("logo2", dia(lx, ly, lr - 8), [(-1.0, 0), (0, 1.4), (1.0, 0)], -6, BRASS2)
me = bpy.data.meshes.new("gem"); r = 9.5
me.from_pydata([(lx, -ly + r, -6), (lx + r, -ly, -6), (lx, -ly - r, -6), (lx - r, -ly, -6), (lx, -ly, 0.5)], [], [(1, 0, 4), (2, 1, 4), (3, 2, 4), (0, 3, 4)]); me.update()
if me.polygons[0].normal.z < 0: me.flip_normals()
link(bpy.data.objects.new("logogem", me), GEM)

# ---------------------------------------------------------------- the six dial plates
for i, (x, y, left) in enumerate(G.plates()):
    pts = octo(x + 5, y + 5, G.PLATE_W - 10, G.PLATE_H - 10, 15)
    prism("plate%d" % i, octo(x + 7, y + 7, G.PLATE_W - 14, G.PLATE_H - 14, 15), -12, -3, PLATE)
    moulding("frame%d" % i, pts, FRAME, -4, BRASS)
    moulding("sel%d" % i, octo(x + 13.6, y + 13.6, G.PLATE_W - 27.2, G.PLATE_H - 27.2, 11.5), [(-1.0, 0.0), (-0.6, 0.5), (0.6, 0.5), (1.0, 0.0)], -3.0, LINE)
    dx, dy = G.dial(i); R, RW, K = G.RING_R, G.RING_W, G.KNOB_R
    # the ring: a brass collar, a channel with the light in it, an inner collar
    lathe("collar%d" % i, dx, dy, [(R + 11.5, -3.2), (R + 11.2, -0.8), (R + 9.6, 1.4), (R + 7.4, 2.0), (R + 5.8, 1.2), (R + 5.4, -2.6), (R - 5.4, -2.6), (R - 5.8, 0.9), (R - 7.4, 1.8), (R - 9.2, 1.2), (R - 10.4, -1.0), (R - 11, -2.8), (0.1, -2.8)], IRON, 160)
    lathe("collarrim%d" % i, dx, dy, [(R + 12.8, -3.2), (R + 12.6, -1.6), (R + 11.8, -0.9), (R + 11.0, -1.6), (R + 10.9, -3.2)], BRASS, 160, cap=False)
    arcband("ring%d" % i, dx, dy, R - 3.6, R + 3.6, -2.5, -135, 135, RING)
    for t in range(11):       # the ticks, brass pins set in the collar
        a = math.radians(-135 + 27 * t); rr = R + 8.4
        lathe("pin", dx + rr * math.sin(a), dy - rr * math.cos(a), [(1.1, 1.0), (1.0, 2.2), (0.5, 2.6), (0.01, 2.7)], BRASS, 16)
    # the little slider's slot
    x0, x1, sy = G.slot(i)
    prism("slotbed%d" % i, octo(x0 - 6, sy - 5, x1 - x0 + 12, 10, 4.5), -8, -2.6, HOLE)
    moulding("slotrim%d" % i, octo(x0 - 6, sy - 5, x1 - x0 + 12, 10, 4.5), [(-0.6, 0), (0, 1.0), (1.0, 1.1), (1.7, 0), (1.9, -1)], -3, BRASS2)
    prism("slotline%d" % i, octo(x0 - 1, sy - 1.7, x1 - x0 + 2, 3.4, 1.6), -4, -1.9, LINE, 0.5, 2)
    tx, ty, tw, th = G.thumb(i)
    prism("thumbbed%d" % i, [(tx - 1, ty - 1), (tx + tw + 1, ty - 1), (tx + tw + 1, ty + th + 1), (tx - 1, ty + th + 1)], -8, -2.7, HOLE)
    moulding("thumbrim%d" % i, [(tx - 1, ty - 1), (tx + tw + 1, ty - 1), (tx + tw + 1, ty + th + 1), (tx - 1, ty + th + 1)], [(-0.4, 0), (0.2, 1.5), (1.4, 1.9), (2.6, 1.2), (3.0, -0.5)], -3, BRASS)
    for sx, sy2, tr in ((26, 26, 35), (G.PLATE_W - 26, 26, 80), (26, G.PLATE_H - 26, 110), (G.PLATE_W - 26, G.PLATE_H - 26, 10)):
        if (sx < 100) == left and False: continue

# ---------------------------------------------------------------- the middle: a deep well with a heavy frame
mx, my, mw, mh = G.MID
prism("wellfloor", octo(mx + 6, my + 6, mw - 12, mh - 12, 22), -40, -20, LEATHER)
moulding("wellwall", octo(mx + 17, my + 17, mw - 34, mh - 34, 17), [(0.0, -14.0), (0.4, 6.0)], -14, IRON)
moulding("bigframe", octo(mx + 6, my + 6, mw - 12, mh - 12, 22), BIG, -4, BRASS)
moulding("midsel", octo(mx + 20.5, my + 20.5, mw - 41, mh - 41, 15), [(-1.2, 0.0), (-0.7, 0.6), (0.7, 0.6), (1.2, 0.0)], -19.5, LINE)
cx, cy, cw, ch = G.CARD
moulding("cardbed", [(cx - 3, cy - 3), (cx + cw + 3, cy - 3), (cx + cw + 3, cy + ch + 3), (cx - 3, cy + ch + 3)], [(-1.0, 0), (-0.6, 2.4), (0.8, 4.0), (2.6, 4.2), (4.2, 3.0), (5.0, 0.6), (5.2, -1)], -20, BRASS2)
prism("card", [(cx - 2, cy - 2), (cx + cw + 2, cy - 2), (cx + cw + 2, cy + ch + 2), (cx - 2, cy + ch + 2)], -20, -18.5, HOLE)
for q in ((36, 36, 20), (mw - 36, 36, 75), (36, mh - 36, 120), (mw - 36, mh - 36, 50)): screw(mx + q[0], my + q[1], 5.0, -20, q[2])
KZ = -18
for k in ("cardl", "cardr"): key(k, *G.KEYS[k])

# ---------------------------------------------------------------- the foot
fx, fy, fw, fh = G.FOOT
prism("foot", octo(fx + 7, fy + 7, fw - 14, fh - 14, 15), -12, -3, PLATE)
moulding("footframe", octo(fx + 5, fy + 5, fw - 10, fh - 10, 15), FRAME, -4, BRASS)
KZ = -3
for k in ("listen", "w0", "w1", "w2", "w3", "w4", "w5", "same", "changes", "limit"): key(k, *G.KEYS[k])
sx, sy, sw, sh = G.SCREEN
prism("screen", octo(sx, sy, sw, sh, 8), -10, -2.7, GLASS)
moulding("screenrim", octo(sx, sy, sw, sh, 8), [(-1.6, 0), (-1.2, 1.2), (0, 2.0), (1.8, 2.4), (3.2, 1.4), (3.8, -1)], -3, BRASS)

# ---------------------------------------------------------------- the knobs
def knob(x, y, phase=0.0, only=False):
    k = G.KNOB_R
    prof = [(k + 2.5, -2.8), (k + 2.5, 1.0), (k + 1.6, 2.4), (k - 0.6, 3.0), (k - 1.4, 3.4), (k - 2.4, 17.0), (k - 3.6, 19.6), (k - 6.2, 20.6), (k - 8.4, 20.2), (k - 9.4, 19.2), (k - 10.6, 18.8), (k - 18, 18.0), (k - 30, 17.4), (0.5, 17.2)]
    o = lathe("knob", x, y, prof, CAP, 440, flutes=20, depth=3.4, phase=phase, flute_from=4, flute_to=6)
    b = lathe("knobband", x, y, [(k - 8.2, 18.6), (k - 8.4, 20.7), (k - 9.3, 21.2), (k - 10.4, 20.6), (k - 10.7, 18.6)], BRASS, 160, cap=False)
    d = lathe("knobboss", x, y, [(7.5, 17.0), (7.2, 18.6), (6.0, 19.6), (3.4, 20.2), (0.4, 20.4)], BRASS2, 64)
    return [o, b, d]
KN = []
for i in range(6): KN += knob(*G.dial(i))

# ---------------------------------------------------------------- the light: one warm key from the top left, a cool fill, a room
def area(name, loc, size, energy, aim, col):
    from mathutils import Vector
    l = bpy.data.lights.new(name, "AREA"); l.size = size; l.energy = energy; l.color = col
    o = bpy.data.objects.new(name, l); o.location = loc; sc.collection.objects.link(o)
    o.rotation_mode = "QUATERNION"; o.rotation_quaternion = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y"); return o
sun = bpy.data.lights.new("sun", "SUN"); sun.energy = float(os.environ.get("SUN", 2.3)); sun.angle = math.radians(7); sun.color = (1.0, 0.83, 0.64)
so = bpy.data.objects.new("sun", sun); sc.collection.objects.link(so); so.rotation_euler = (math.radians(38), 0, math.radians(38))     # from the top left
from mathutils import Vector
so.rotation_mode = "QUATERNION"; so.rotation_quaternion = Vector((0.55, -0.72, -1.05)).to_track_quat("-Z", "Y")
area("soft", (-200, 500, 900), 900, 2.6e6, (W * 0.45, -H * 0.4, 0), (1.0, 0.86, 0.70))
area("fill", (W * 1.3, -H * 1.3, 700), 700, 0.9e6, (W * 0.6, -H * 0.6, 0), (0.62, 0.74, 1.0))
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
bg = w.node_tree.nodes["Background"]; bg.inputs["Strength"].default_value = float(os.environ.get("ENV", 0.16))
env = w.node_tree.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(os.path.join(bpy.utils.system_resource("DATAFILES"), "studiolights", "world", "interior.exr"))
w.node_tree.links.new(env.outputs["Color"], bg.inputs["Color"])

def shoot(name, border=None):
    sc.render.use_border = border is not None; sc.render.use_crop_to_border = border is not None
    if border:
        x, y, bw, bh = border
        sc.render.border_min_x, sc.render.border_max_x = x / W, (x + bw) / W
        sc.render.border_min_y, sc.render.border_max_y = 1 - (y + bh) / H, 1 - y / H
    sc.render.filepath = os.path.join(OUT, name + ".png"); bpy.ops.render.render(write_still=True); print("wrote", name, flush=True)

if WHAT in ("all", "base"): lights(False); shoot("base")
if WHAT in ("all", "lit"): lights(True); shoot("lit")
if WHAT in ("all", "knob"):
    lights(False)
    x, y = G.dial(0); r = 52
    for o in KN: o.hide_render = True
    for s in range(9):
        ph = -math.radians(18.0 * s / 9); os_ = knob(x, y, ph); shoot("knob%d" % s, (x - r, y - r, 2 * r, 2 * r))
        for o in os_: bpy.data.objects.remove(o, do_unlink=True)
    for o in KN: o.hide_render = False
if WHAT in ("all", "parts"):          # loose parts on nothing: the pointer, the slider's stud, the dots
    for o in list(sc.objects):
        if o.type == "MESH": o.hide_render = True
    sc.render.film_transparent = True
    IVORY = lamp("ivory", (0.75, 0.62, 0.42), (1.0, 0.72, 0.40), 0.9, rough=0.35, coat=0.4)
    lights(True)
    x, y = 200, 200; k = G.KNOB_R
    o = prism("ptr", [(x - 1.5, y - k + 12.5), (x + 1.5, y - k + 12.5), (x + 1.5, y - k + 27), (x, y - k + 29), (x - 1.5, y - k + 27)], 17, 19.6, IVORY, 0.8, 3)
    shoot("pointer", (x - 50, y - 50, 100, 100)); o.hide_render = True
    lights(False)
    def stud(r, top, mat):
        me = bpy.data.meshes.new("stud"); q = r * 0.42
        v = [(x, -y + r, 0), (x + r, -y, 0), (x, -y - r, 0), (x - r, -y, 0), (x, -y + q, top), (x + q, -y, top), (x, -y - q, top), (x - q, -y, top)]
        me.from_pydata(v, [], [(1, 0, 4, 5), (2, 1, 5, 6), (3, 2, 6, 7), (0, 3, 7, 4), (7, 6, 5, 4)]); me.update()
        if me.polygons[-1].normal.z < 0: me.flip_normals()
        ob = link(bpy.data.objects.new("stud", me), mat); md = ob.modifiers.new("b", "BEVEL"); md.width = 0.5; md.segments = 3; return ob
    o = stud(8.5, 6, BRASS); shoot("stud", (x - 10, y - 10, 20, 20)); o.hide_render = True
    o1 = moulding("dotrim", dia(x, y, 6.5), [(-1.2, 0), (-0.8, 1.2), (0.3, 1.7), (1.4, 0.8), (1.7, -1)], 0, BRASS); o2 = stud(5.5, 2.6, GEM)
    shoot("dot_off", (x - 10, y - 10, 20, 20)); lights(True); shoot("dot_on", (x - 10, y - 10, 20, 20))
