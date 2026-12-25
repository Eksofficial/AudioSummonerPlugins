# Preview of a small object for each of Cabal's eleven engines, in the style of the drum machines' art (flat shading, ink lines).
# Nothing in the plugin reads this. bpy 5.x:  python3 -I minis.py <outdir> [name ...]
import bpy, math, sys, os
from mathutils import Vector, Matrix

OUT = sys.argv[1]; ONLY = sys.argv[2:]; os.makedirs(OUT, exist_ok=True)
W, H, PX, EL, CZ = 800, 544, 137, math.radians(26), .80       # pixels; pixels a unit; the camera's height; the height at the middle
TAU = math.tau

BODY = dict(base=0x3a3f4a, base2=0x2c3038, iron=0x6b7280, dark=0x23262d, wood=0x8a6440, wood2=0x6c4c30, brass=0xc2a25e,
            bone=0xece6d6, leather=0x5a3440, steel=0xc9cdd6, wax=0x4a3226)
# the colour of the layer the engine sits in (CabalColours.h, the eight slots), here one per engine
ACCENT = dict(choir=0xf0a9c4, iron=0x5e8ab8, strings=0xb7ac6c, flame=0xb98be0, codex=0x8ad6bc, breath=0xb08a4e, idol=0xaec2fc,
              relic=0x62ab85, dust=0xe2c04e, witness=0x5fd0f2, legion=0xd9622e)


def lin(h):
    c = ((h >> 16) & 255, (h >> 8) & 255, h & 255)
    return tuple(((q / 255) / 12.92 if q / 255 <= .04045 else ((q / 255 + .055) / 1.055) ** 2.4) for q in c) + (1,)


def material(name, colour, flat=False):
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; t.nodes.clear(); N = t.nodes.new
    out = N('ShaderNodeOutputMaterial'); e = N('ShaderNodeEmission'); t.links.new(e.outputs[0], out.inputs[0]); c = lin(colour)
    if flat: e.inputs[0].default_value = c; return m
    g = N('ShaderNodeNewGeometry'); d = N('ShaderNodeVectorMath'); d.operation = 'DOT_PRODUCT'
    d.inputs[1].default_value = Vector((-.52, -.42, .86)).normalized(); t.links.new(g.outputs['Normal'], d.inputs[0])
    r = N('ShaderNodeValToRGB'); r.color_ramp.interpolation = 'CONSTANT'; E = r.color_ramp.elements
    E[0].position = 0; E[0].color = (.30, .28, .36, 1); E[1].position = .18; E[1].color = (.50, .47, .56, 1)
    for p, q in ((.42, (.74, .72, .78, 1)), (.70, (1, 1, 1, 1)), (.93, (1.16, 1.15, 1.12, 1))): x = E.new(p); x.color = q
    t.links.new(d.outputs['Value'], r.inputs[0])
    a = N('ShaderNodeVectorMath'); a.operation = 'MULTIPLY'; a.inputs[1].default_value = c[:3]
    t.links.new(r.outputs[0], a.inputs[0]); t.links.new(a.outputs[0], e.inputs[0]); return m


def add(verts, faces, m, smooth=False):
    me = bpy.data.meshes.new('p'); me.from_pydata([tuple(v) for v in verts], [], faces); me.validate()
    o = bpy.data.objects.new('p', me); bpy.context.scene.collection.objects.link(o); me.materials.append(m)
    import bmesh
    b = bmesh.new(); b.from_mesh(me); bmesh.ops.recalc_face_normals(b, faces=b.faces)
    bmesh.ops.split_edges(b, edges=[e for e in b.edges if smooth and len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(32)])
    b.to_mesh(me); b.free()
    if smooth:
        for f in me.polygons: f.use_smooth = len(f.vertices) == 4
    return o


def lathe(prof, m, n=48, at=(0, 0, 0), tilt=None, smooth=True, cap=True):
    """prof: (radius, height) pairs, turned about the upright axis"""
    v, f = [], []; at = Vector(at); R = tilt or Matrix.Identity(3)
    for r, h in prof: v += [at + R @ Vector((r * math.cos(TAU * (i + .5) / n), r * math.sin(TAU * (i + .5) / n), h)) for i in range(n)]
    for j in range(len(prof) - 1): f += [(j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i) for i in range(n)]
    if cap: f += [tuple(range(n))[::-1], tuple(range((len(prof) - 1) * n, len(prof) * n))]
    return add(v, f, m, smooth)


def tube(pts, r, m, n=10, closed=False):
    v, f = [], []; K = len(pts); pts = [Vector(p) for p in pts]
    for i, p in enumerate(pts):
        d = (pts[(i + 1) % K if closed else min(K - 1, i + 1)] - pts[i - 1 if closed else max(0, i - 1)]).normalized()
        s = d.cross(Vector((0, 0, 1)) if abs(d.z) < .9 else Vector((0, 1, 0))).normalized(); u = s.cross(d)
        v += [p + s * r * math.cos(TAU * q / n) + u * r * math.sin(TAU * q / n) for q in range(n)]
    for i in range(K if closed else K - 1):
        j = (i + 1) % K; f += [(i * n + q, i * n + (q + 1) % n, j * n + (q + 1) % n, j * n + q) for q in range(n)]
    if not closed: f += [tuple(range(n)), tuple(range((K - 1) * n, K * n))]
    return add(v, f, m, True)


def box(at, size, m, rot=(0, 0, 0)):
    at = Vector(at); R = (Matrix.Rotation(rot[2], 3, 'Z') @ Matrix.Rotation(rot[1], 3, 'Y') @ Matrix.Rotation(rot[0], 3, 'X'))
    sx, sy, sz = (q / 2 for q in size)
    v = [at + R @ Vector((x * sx, y * sy, z * sz)) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    return add(v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], m)


def ring(centre, radius, thick, m, rot=(0, 0, 0), n=64):
    c = Vector(centre); R = (Matrix.Rotation(rot[2], 3, 'Z') @ Matrix.Rotation(rot[1], 3, 'Y') @ Matrix.Rotation(rot[0], 3, 'X'))
    return tube([c + R @ Vector((radius * math.cos(TAU * i / n), radius * math.sin(TAU * i / n), 0)) for i in range(n)], thick, m, 10, True)


def flame(at, h, m, m2):
    for k, mm in ((1.0, m), (.55, m2)):
        lathe([(.001, 0), (.13 * k, .10 * h), (.16 * k, .26 * h * k), (.09 * k, .55 * h * k), (.001, h * k)], mm, 20, (at[0], at[1] - (0 if k == 1 else .12), at[2]))


def mats(name):
    M = {k: material(k, v) for k, v in BODY.items()}
    M['accent'] = material('accent_' + name, ACCENT[name]); M['glow'] = material('glow_' + name, ACCENT[name], True)
    M['white'] = material('white', 0xfff6e8, True)
    return M


def dais(M, r=1.88):
    lathe([(r, -.34), (r, -.14), (r - .08, -.08)], M['base2'], 12, smooth=False)
    lathe([(r - .16, -.14), (r - .16, 0), (r - .24, .02)], M['base'], 12, smooth=False)
    ring((0, 0, .04), r - .42, .045, M['accent'])


# ---------------- the eleven ----------------
def relic(M):   # crystals: one for each band of partials; their heights are what Odd, Even and the curve move
    lathe([(1.25, 0), (1.25, .18), (1.05, .28)], M['dark'], 8, smooth=False)
    hs = [1.9, 1.15, 1.55, .8, 1.2, .6, .95, .45, .7]
    xs = [0, -.45, .45, -.85, .85, -1.0, 1.0, -.5, .55]; ys = [.2, 0, .02, .12, .1, -.45, -.45, -.65, -.62]
    for i, (h, x, y) in enumerate(zip(hs, xs, ys)):
        t = Matrix.Rotation(x * .14, 3, 'Y')
        lathe([(.19, 0), (.21, h * .78), (.001, h + .14)], M['accent'] if i % 2 == 0 else M['bone'], 6, (x, y, .26), t, smooth=False)


def codex(M):   # an open book: each page is a frame of the wavetable; the ribbon is Morph
    for s in (-1, 1):
        a = s * math.radians(14)
        box((s * .86, 0, .42), (1.74, 1.66, .10), M['leather'], (math.radians(24), -a, 0))
        for k in range(3): box((s * .84, -.02 - .01 * k, .50 + .045 * k), (1.60, 1.52, .045), M['bone'], (math.radians(24), -a, 0))
        R = Matrix.Rotation(-a, 3, 'Y') @ Matrix.Rotation(math.radians(24), 3, 'X'); c = Vector((s * .84, -.04, .66))
        for row in range(4):
            y = -.50 + .33 * row
            tube([c + R @ Vector((-.62 + 1.24 * i / 40, y + (.09 + .02 * row) * math.sin(TAU * (1 + row * .5) * i / 40), 0)) for i in range(41)], .013, M['accent'] if row == 1 else M['dark'], 6)
    tube([(0, .72, .72), (.04, .1, .50), (.08, -.55, .24), (.30, -1.05, .06), (.34, -1.3, .04)], .06, M['glow'], 8)


def dust(M):    # an hourglass: the sand is the sound, the falling grains are the grains
    lathe([(1.0, 0), (1.0, .16)], M['wood'], 32); lathe([(.70, 2.45), (1.0, 2.45), (1.0, 2.61), (.70, 2.61), (.70, 2.45)], M['wood'], 32, smooth=False, cap=False)
    for k in range(3):
        q = TAU * k / 3 + .5; tube([(.86 * math.cos(q), .86 * math.sin(q), .14), (.86 * math.cos(q), .86 * math.sin(q), 2.47)], .06, M['brass'])
    prof = [(.66, .17), (.62, .55), (.34, .98), (.09, 1.30), (.34, 1.63), (.62, 2.06), (.66, 2.44)]
    for k in range(10):
        q = TAU * (k + .5) / 10
        if math.sin(q) < -.55: continue          # (the front is open, so the sand can be seen)
        tube([(r * math.cos(q), r * math.sin(q), z) for r, z in prof], .016, M['steel'], 6)
    for r, z in ((.66, .55), (.66, 2.06)): ring((0, 0, z), r - .04, .018, M['steel'])
    lathe([(.60, .18), (.50, .34), (.20, .62), (.001, .74)], M['accent'], 32)
    lathe([(.06, 1.33), (.30, 1.62), (.50, 1.90), (.001, 1.95)], M['accent'], 32)
    for i, (x, z) in enumerate(((0, 1.24), (.02, 1.08), (-.03, .93), (.01, .82), (-.01, .72))): box((x, -.02, z), (.055, .055, .055), M['glow'], (i, i * .7, i * .3))


def iron(M):    # a bell on its yoke (the body can be a bar, a plate, a drum or a bell) and what strikes it
    for x in (-1.2, 1.2):
        box((x, 0, 1.2), (.22, .34, 2.4), M['wood'], (0, x * -.05, 0)); box((x, 0, .09), (.5, .75, .18), M['wood2'])
    box((0, 0, 2.42), (2.75, .36, .26), M['wood2'])
    lathe([(.92, .42), (.80, .52), (.62, .84), (.50, 1.30), (.45, 1.72), (.30, 1.95), (.001, 2.02)], M['accent'], 48)
    ring((0, 0, .52), .80, .045, M['brass']); ring((0, 0, 1.55), .48, .035, M['brass'])
    tube([(0, 0, 2.0), (0, 0, 2.3)], .09, M['iron'])
    tube([(1.95, -.9, .30), (1.0, -.66, .92)], .065, M['wood']); box((.93, -.64, .98), (.30, .52, .30), M['iron'], (0, math.radians(-35), math.radians(14)))


def strings(M):  # a lyre: one string or two are plucked or bowed; the pick can be pulled
    box((0, 0, .34), (1.9, .66, .62), M['wood']); box((0, -.34, .34), (1.1, .03, .16), M['dark'])
    for s in (-1, 1): tube([(s * .85, 0, .6), (s * 1.12, 0, 1.25), (s * .98, 0, 1.95), (s * 1.18, 0, 2.55)], .12, M['wood2'], 14)
    tube([(-1.3, 0, 2.30), (1.3, 0, 2.30)], .10, M['brass'], 14)
    for i in range(6):
        x = -.62 + .248 * i; bend = -.20 if i == 3 else 0
        tube([(x, -.38, .60), (x, -.30 + bend, 1.45), (x, -.12, 2.30)], .034, M['glow'] if i == 3 else M['white'], 6)
    box((.14, -.62, 1.40), (.30, .06, .34), M['accent'], (0, math.radians(45), 0))
    for x in (-1.0, 1.0): lathe([(.14, 0), (.14, .14)], M['accent'], 16, (x, -.36, .3), Matrix.Rotation(math.radians(90), 3, 'X'))


def breath(M):   # pipes over a bellows: squeezing the bellows is the breath
    box((.25, .1, .42), (2.1, .9, .34), M['wood'])
    for i, (h, r) in enumerate(((2.05, .22), (1.65, .19), (1.30, .17), (1.0, .15))):
        x = -.5 + .5 * i
        lathe([(.06, .58), (r, .92), (r, .92 + h * .85)], M['brass'], 24, (x, .1, 0)); lathe([(r + .04, .92 + h * .85), (r + .04, .98 + h * .85)], M['accent'], 24, (x, .1, 0))
        box((x, .1 - r - .005, 1.08), (r * 1.1, .05, .11), M['dark'])
    for k in range(4): box((-1.45, 0, .16 + .17 * k), (.95 - .03 * (k % 2), .86, .09), M['accent'] if k % 2 else M['dark'], (0, math.radians(-4 * k), 0))
    box((-1.45, 0, .84), (1.05, .94, .13), M['wood2'], (0, math.radians(-17), 0)); tube([(-.95, 0, .3), (-.7, .1, .42)], .1, M['wood2'])
    tube([(-1.75, 0, .95), (-1.95, 0, 1.45)], .06, M['iron']); lathe([(.11, 0), (.11, .12)], M['bone'], 16, (-1.96, 0, 1.45))


def choir(M):    # three horns: bass, tenor, high. Their mouths open and their throats lengthen with the vowel
    for x, y, h, r, lean in ((-1.05, .15, 1.45, .50, -.22), (0, .35, 2.10, .66, 0), (1.08, .1, 1.15, .42, .24)):
        T = math.radians(8); t = Matrix.Rotation(lean, 3, 'Y') @ Matrix.Rotation(T, 3, 'X')
        lathe([(.34, 0), (.30, .18)], M['wood2'], 24, (x, y, 0))
        prof = [(.09, .12), (.10, h * .40), (.13, h * .58), (.19, h * .72), (.29, h * .84), (r * .74, h * .93), (r, h)]
        lathe(prof, M['accent'], 40, (x, y, 0), t, cap=False)
        lathe([(r - .05, h - .004), (r * .62, h - .09), (.02, h - .14)], M['leather'], 40, (x, y, 0), t, cap=False)
        ring(Vector((x, y, 0)) + t @ Vector((0, 0, h)), r, .05, M['brass'], (T, lean, 0))
        for u, rr in ((.30, .13), (.52, .15)): ring(Vector((x, y, 0)) + t @ Vector((0, 0, h * u)), rr, .035, M['brass'], (T, lean, 0))


def flame_(M):   # four braziers, one for each operator; the chains show the algorithm, the flames their levels
    pos = [(-1.15, .15), (-.35, -.65), (.55, .55), (1.2, -.35)]; hs = [1.15, .8, .95, .6]
    for (x, y), h in zip(pos, hs):
        lathe([(.30, 0), (.10, .12), (.09, .55), (.34, .78), (.34, .86)], M['iron'], 16, (x, y, 0), smooth=False)
        flame((x, y, .84), h, M['glow'], M['white'])
    for a, b in ((0, 1), (1, 2), (2, 3)):
        p, q = Vector((*pos[a], .70)), Vector((*pos[b], .70))
        for i in range(1, 8):
            u = i / 8; c = p.lerp(q, u) + Vector((0, 0, -.30 * math.sin(math.pi * u))); ring(c, .085, .022, M['brass'], (math.radians(90) if i % 2 else 0, 0, math.atan2(q.y - p.y, q.x - p.x)), 16)


def idol(M):     # two oscillators as two rings about a stone: Sync locks them, FM tilts one into the other
    lathe([(.62, 0), (.40, .22), (.16, .42), (.14, .62)], M['dark'], 8, smooth=False)
    c = (0, 0, 1.65)
    ring(c, 1.10, .085, M['accent'], (math.radians(78), math.radians(14), math.radians(18)))
    ring(c, .84, .075, M['brass'], (math.radians(18), math.radians(-24), 0))
    ring(c, 1.28, .025, M['iron'], (math.radians(90), 0, math.radians(-30)))
    lathe([(.001, -.40), (.30, -.08), (.001, .46)], M['bone'], 6, c, smooth=False)
    for q in (0, math.pi): lathe([(.001, -.12), (.12, 0), (.001, .12)], M['glow'], 8, (1.10 * math.cos(q), .2 * math.cos(q), 1.65 + .27 * math.cos(q)), smooth=False)


def witness(M):  # a wax cylinder: the grooves are the recording, the needle is the playhead, the two collars are Start and End
    box((0, 0, .22), (2.7, 1.1, .4), M['wood']);
    for x in (-1.12, 1.12): box((x, 0, .68), (.16, .5, .58), M['brass'])
    T = Matrix.Rotation(math.radians(90), 3, 'Y'); at = (-1.0, 0, .9)
    lathe([(.42, 0), (.42, 2.0)], M['wax'], 48, at, T)
    for i in range(16): ring((-.9 + .12 * i, 0, .9), .425, .010, M['bone'] if i % 5 == 0 else M['dark'], (0, math.radians(90), 0))
    for x in (-.66, .52): ring((x, 0, .9), .45, .045, M['accent'], (0, math.radians(90), 0))
    tube([(.35, .55, .42), (.3, .45, 1.55), (.05, .05, 1.42), (.0, -.02, 1.33)], .045, M['iron']); lathe([(.001, 0), (.11, .16), (.11, .22)], M['glow'], 16, (0, -.02, 1.30))
    lathe([(.07, 0), (.11, .35), (.28, .70), (.62, .95)], M['brass'], 32, (.3, .45, 1.5), Matrix.Rotation(math.radians(38), 3, 'X') @ Matrix.Rotation(math.radians(28), 3, 'Y'), cap=False)
    tube([(1.2, 0, .9), (1.5, 0, .9), (1.5, -.3, .72)], .05, M['iron']); lathe([(.09, 0), (.09, .22)], M['bone'], 16, (1.5, -.3, .62))


def legion(M):   # a muster table: a token for every model, grouped by family; turn the table, and the chosen one stands up in the middle
    lathe([(1.62, 0), (1.62, .26), (1.52, .32)], M['wood'], 48)
    lathe([(.62, .32), (.62, .46)], M['dark'], 32)
    fam = [M['accent'], M['bone'], M['brass'], M['iron'], M['leather'], M['steel']]; counts = [10, 5, 8, 6, 5, 7]; k = 0
    for f, n in enumerate(counts):
        for j in range(n):
            q = TAU * (k + f * .35) / (41 + 6 * .35) - math.pi / 2; x, y = 1.34 * math.cos(q), 1.34 * math.sin(q); k += 1
            box((x, y, .45), (.10, .13, .30), fam[f], (0, 0, q))
    lathe([(.30, .46), (.22, .70), (.14, 1.35)], M['accent'], 6, smooth=False)
    lathe([(.001, 1.35), (.34, 1.75), (.001, 2.30)], M['accent'], 6, smooth=False)
    ring((0, 0, 1.75), .50, .03, M['brass'], (math.radians(20), 0, 0)); ring((0, 0, .47), .92, .02, M['glow'])


ALL = dict(relic=relic, codex=codex, dust=dust, iron=iron, strings=strings, breath=breath, choir=choir, flame=flame_, idol=idol, witness=witness, legion=legion)


def render(name):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
    M = mats(name); dais(M); ALL[name](M)
    r = sc.render; r.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 16; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 0
    r.film_transparent = True; r.resolution_x, r.resolution_y = W, H; r.image_settings.file_format = 'PNG'; r.image_settings.color_mode = 'RGBA'; sc.view_settings.view_transform = 'Standard'
    cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = W / PX; co = bpy.data.objects.new('c', cam); sc.collection.objects.link(co); sc.camera = co
    U = Vector((0, math.sin(EL), math.cos(EL))); F = Vector((0, math.cos(EL), -math.sin(EL))); co.location = U * CZ - F * 40; co.rotation_euler = (math.pi / 2 - EL, 0, 0); cam.clip_end = 100
    r.use_freestyle = True; vl = sc.view_layers[0]; vl.use_freestyle = True; fs = vl.freestyle_settings; fs.crease_angle = math.radians(150)
    ls = fs.linesets.new('l') if not fs.linesets else fs.linesets[0]; ls.select_silhouette = True; ls.select_border = True; ls.select_crease = True
    if not ls.linestyle: ls.linestyle = bpy.data.linestyles.new('s')
    ls.linestyle.thickness = 2.6; ls.linestyle.color = (.004, .003, .008); r.line_thickness_mode = 'ABSOLUTE'
    r.filepath = f'{OUT}/{name}.png'; bpy.ops.render.render(write_still=True)


for n in ALL:
    if not ONLY or n in ONLY: render(n)
