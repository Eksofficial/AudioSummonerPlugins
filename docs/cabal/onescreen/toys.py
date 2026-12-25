# Moving versions of Cabal's eleven engine toys, built on docs/cabal/minis/minis.py (branch claude/blissful-cray-39tvs9).
#   python3 -I toys.py <outdir> <frames> <scale> [name[:shard/of] ...]     then     python3 -I compose.py
import bpy, math, sys, os, json
from mathutils import Vector, Matrix

OUT = sys.argv[1]; NF = int(sys.argv[2]); SC = float(sys.argv[3]); ONLY = sys.argv[4:]; os.makedirs(OUT, exist_ok=True)
W, H, PX, EL, CZ = int(800 * SC), int(544 * SC), 137 * SC, math.radians(26), .80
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


# ---------------- helpers for motion ----------------
def clamp(x, a=0., b=1.): return max(a, min(b, x))
def sm(x): x = clamp(x); return x * x * (3 - 2 * x)
def seg(u, a, b): return sm((u - a) / (b - a))
def bump(u, a, b, c, d): return seg(u, a, b) * (1 - seg(u, c, d))     # up a..b, held, down c..d
def mix(a, b, t): return a + (b - a) * t
def V(*a): return Vector(a)
def RX(a): return Matrix.Rotation(a, 3, 'X')
def RY(a): return Matrix.Rotation(a, 3, 'Y')
def RZ(a): return Matrix.Rotation(a, 3, 'Z')

def noink(o):
    c = bpy.data.collections.get('noink')
    if not c: c = bpy.data.collections.new('noink'); bpy.context.scene.collection.children.link(c)
    bpy.context.scene.collection.objects.unlink(o); c.objects.link(o); return o

def path(keys, u):
    """keys: (time, point, pressed); eased travel between them; loops"""
    for (a, p, d), (b, q, e) in zip(keys, keys[1:]):
        if a <= u <= b: return (Vector(p).lerp(Vector(q), sm((u - a) / (b - a) if b > a else 1)), d)
    return (Vector(keys[-1][1]), keys[-1][2])

def wave(centre, r, m, thick, a0=0, a1=TAU, rot=None, n=40):
    """a sound wave: a thin arc without ink, so it stays light"""
    if thick < .004: return
    R = rot or Matrix.Identity(3); c = Vector(centre)
    closed = a1 - a0 >= TAU - 1e-3
    pts = [c + R @ V(r * math.cos(a0 + (a1 - a0) * i / n), r * math.sin(a0 + (a1 - a0) * i / n), 0) for i in range(n if closed else n + 1)]
    noink(tube(pts, thick, m, 6, closed))

# ---------------- the eleven, each a loop over u in 0..1 ; returns the hand (point, pressed) or None ----------------
def relic(M, u):
    lathe([(1.50, 0), (1.50, .14), (1.38, .24)], M['dark'], 12, smooth=False)
    A = [1.75, 1.45, 1.22, 1.02, .86, .72, .60, .50, .42]        # a falling spectrum
    B = [.55, 1.35, .60, 1.80, .80, 1.55, .50, 1.05, .40]        # a shaped one
    xs = [-1.28 + .32 * i for i in range(9)]
    go, back = seg(u, .10, .42), seg(u, .58, .90)
    hx = mix(-1.5, 1.5, go) if u < .5 else mix(1.5, -1.5, back)
    hz = None
    for i, x in enumerate(xs):
        if u < .5: t = sm((hx - x + .12) / .3)
        else: t = 1 - sm((x - hx + .12) / .3)
        h = mix(A[i], B[i], t); y = .34 * (x / 1.3) ** 2 - .18
        near = abs(hx - x) < .17 and (.10 < u < .42 or .58 < u < .90)
        m = M['white'] if near else (M['accent'] if i % 2 == 0 else M['bone'])
        lathe([(.155, 0), (.172, h * .80), (.001, h + .18)], m, 6, (x, y, .22), RY(x * .07), smooth=False)
    def top(x):
        i = int(clamp(round((x + 1.28) / .32), 0, 8)); f = clamp((x + 1.28) / .32, 0, 8); j = int(f); k = min(8, j + 1)
        src = (B if x < hx else A) if u < .5 else (A if x > hx else B)
        return mix(src[j], src[k], f - j) + .45
    on = .10 <= u <= .42 or .58 <= u <= .90
    x = clamp(hx, -1.28, 1.28)
    if on: return (V(x, -.2, top(x)), True)
    if u < .10: return path([(0, (-1.28, -.5, 2.6), False), (.10, (-1.28, -.2, A[0] + .45), True)], u)
    if u < .58: return path([(.42, (1.28, -.2, B[8] + .45), False), (.58, (1.28, -.2, B[8] + .45), False)], u)
    return path([(.90, (-1.28, -.2, A[0] + .45), False), (1, (-1.28, -.5, 2.6), False)], u)


def codex(M, u):
    morph = bump(u, .14, .44, .62, .90)
    for s in (-1, 1):
        a = s * math.radians(14)
        box((s * .86, 0, .42), (1.74, 1.66, .10), M['leather'], (math.radians(24), -a, 0))
        for k in range(3): box((s * .84, -.02 - .01 * k, .50 + .045 * k), (1.60, 1.52, .045), M['bone'], (math.radians(24), -a, 0))
        R = RY(-a) @ RX(math.radians(24)); c = V(s * .84, -.04, .665)
        for row in range(4):
            y = -.50 + .33 * row
            def f(i):
                q = (i / 60 * (2 + (row % 3) * .5) + u * (1 if s < 0 else 1)) % 1
                sine = math.sin(TAU * q); saw = 1.7 * (2 * q - 1) if row % 2 == 0 else (1 if q < .5 else -1)
                return mix(sine, clamp(saw, -1.2, 1.2), morph) * (.085 + .008 * row)
            tube([c + R @ V(-.62 + 1.24 * i / 60, y + f(i), 0) for i in range(61)], .014, M['accent'] if row == 1 else M['dark'], 6)
    end = V(.30 + .28 * morph, -1.10 - .55 * morph, .12 - .06 * morph)
    tube([(0, .72, .74), (.04, .1, .52), (.08, -.55, .27), V(.08, -.55, .27).lerp(end, .6), end], .07, M['glow'], 8)
    lathe([(.001, -.14), (.15, .0), (.09, .12), (.001, .16)], M['accent'], 10, end + V(.03, -.10, .02), RX(math.radians(70)), smooth=False)
    hand = end + V(.03, -.12, .06)
    return (hand, .12 <= u <= .92)


def dust(M, u):
    p = .12 + .76 * bump(u, .12, .45, .58, .90)                  # position in the sound: how much sand has run through
    lathe([(1.0, 0), (1.0, .16)], M['wood'], 32); lathe([(.70, 2.45), (1.0, 2.45), (1.0, 2.61), (.70, 2.61), (.70, 2.45)], M['wood'], 32, smooth=False, cap=False)
    for q in (math.pi / 2, math.radians(200), math.radians(340)):
        tube([(.90 * math.cos(q), .90 * math.sin(q), .14), (.90 * math.cos(q), .90 * math.sin(q), 2.47)], .06, M['brass'])
    prof = [(.66, .17), (.62, .55), (.34, .98), (.09, 1.30), (.34, 1.63), (.62, 2.06), (.66, 2.44)]
    def R(z):
        pts = sorted(((h, r) for r, h in prof))
        for (a, ra), (b, rb) in zip(pts, pts[1:]):
            if a <= z <= b: return mix(ra, rb, (z - a) / (b - a))
        return pts[-1][1]
    for q in (.04, math.pi - .04):
        noink(tube([(r * math.cos(q), r * math.sin(q), z) for r, z in prof], .020, M['steel'], 6))
    for r, z in ((.66, .42), (.65, 2.22)): wave((0, 0, z), r - .02, M['steel'], .016)
    top = 1.40 + .72 * (1 - p)
    zs = [1.33 + (top - 1.33) * i / 6 for i in range(7)]
    lathe([(max(.06, R(z) - .06), z) for z in zs] + [(.001, top - .10 * (1 - p) - .02)], M['accent'], 32)
    hb = .10 + .80 * p
    zs = [.18 + hb * .45 * i / 4 for i in range(5)]
    lathe([(R(z) - .07, z) for z in zs] + [((R(.18 + hb * .45) - .07) * .5, .18 + hb * .80), (.001, .18 + hb)], M['accent'], 32)
    floor = .18 + hb
    for i in range(7):
        f = (i / 7 + u * 8) % 1; z = 1.30 - (1.30 - floor) * f * f
        noink(box((.035 * math.sin(i * 2.3), -.05, z), (.060, .060, .060), M['glow'], (i + u * TAU * 3, i * .7, i * .3)))
    hy = lambda z: V(R(z) * .55, -R(z) * .8, z)
    on = .10 <= u <= .92
    z = 1.40 + .72 * (1 - p)
    return (V(.25, -.55, z + .02), on)


def iron(M, u):
    hits = (.24, .66)
    swing, ring_t = 0., []
    for h in hits:
        t = (u - h) % 1
        amp = .16 * math.exp(-t * 6.5) * (1 - sm((t - .55) / .3)); swing += amp * math.sin(TAU * t * 5.5)
        ring_t.append(t)
    for x in (-1.2, 1.2):
        box((x, 0, 1.2), (.22, .34, 2.4), M['wood'], (0, x * -.05, 0)); box((x, 0, .09), (.5, .75, .18), M['wood2'])
    box((0, 0, 2.42), (2.75, .36, .26), M['wood2'])
    P = V(0, 0, 2.3); R = RY(swing); at = P - R @ P
    lathe([(.92, .42), (.80, .52), (.62, .84), (.50, 1.30), (.45, 1.72), (.30, 1.95), (.001, 2.02)], M['accent'], 48, at, R)
    lathe([(.86, .405), (.50, .50), (.001, .52)], M['dark'], 40, at, R)
    for r, z, th in ((.80, .52, .045), (.48, 1.55, .035)):
        tube([at + R @ V(r * math.cos(TAU * i / 48), r * math.sin(TAU * i / 48), z) for i in range(48)], th, M['brass'], 8, True)
    tube([P + R @ V(0, 0, -.3), P], .09, M['iron'])
    lathe([(.001, -.12), (.13, 0), (.001, .12)], M['dark'], 10, P + RY(-swing * 2.2) @ V(0, -.1, -1.95))
    for t in ring_t:
        if t < .30:
            k = t / .30
            for j, sc in enumerate((1.0, .72)):
                for a in (0, math.pi):
                    wave((0, -.2, 1.05), (1.02 + .75 * k) * (sc + .2 * j), M['glow'], .030 * (1 - k), a - .5, a + .5, RX(math.pi / 2))
    # mallet: drawn back, then let go
    pull = 0.
    for h in hits:
        d = (u - h + .5) % 1 - .5
        if -.20 <= d < -.045: pull = max(pull, sm((d + .20) / .155))
        elif -.045 <= d < 0: pull = max(pull, 1 - ((d + .045) / .045) ** 2)
        elif 0 <= d < .12: pull = max(pull, .35 * math.sin(math.pi * d / .12))
    C = V(.66, -.55, .98); G = V(1.95, -1.05, .34); d = C - G
    axis = d.cross(V(0, 0, 1)).normalized()
    head = G + Matrix.Rotation(.75 * pull, 3, axis) @ d
    tube([G, head], .065, M['wood'])
    lathe([(.001, -.24), (.17, -.19), (.19, 0), (.17, .19), (.001, .24)], M['bone'], 16, head, Matrix.Rotation(.75 * pull, 3, axis) @ RY(-.6), smooth=False)
    return (G.lerp(head, .22), True)


def strings(M, u):
    box((0, 0, .34), (1.9, .66, .62), M['wood']); box((0, -.34, .34), (1.1, .03, .16), M['dark'])
    for s in (-1, 1): tube([(s * .85, 0, .6), (s * 1.12, 0, 1.25), (s * .98, 0, 1.95), (s * 1.18, 0, 2.55)], .12, M['wood2'], 14)
    tube([(-1.3, 0, 2.30), (1.3, 0, 2.30)], .10, M['brass'], 14)
    frame = round(u * NF)
    pull = seg(u, .09, .22) if u < .23 else 0.
    ringing = math.exp(-(u - .23) * 9) * (1 - seg(u, .42, .50)) if .23 <= u < .5 else 0.
    bowing = bump(u, .58, .63, .90, .97)
    bow_x = -.35 + .75 * math.sin(TAU * (u - .60) / .17)
    for i in range(6):
        x = -.62 + .248 * i
        dx, dy = 0., 0.
        if i == 3: dx, dy = .30 * pull, -.34 * pull
        amp = (.25 * ringing if i == 3 else 0) + (.13 * bowing if i in (2, 3) else 0)
        sgn = 1 if (frame + i) % 2 else -1
        def bend(z, k, i=i): return math.sin(math.pi * clamp((z - .60) / 1.70)) * k
        def string(off, m, r, ink):
            pts = [V(x + dx * (1 - abs(z - 1.35) / (.75 if z < 1.35 else .95)) + bend(z, off), -.38 + (z - .6) * .153 + dy * (1 - abs(z - 1.35) / (.75 if z < 1.35 else .95)), z) for z in [.6, .85, 1.1, 1.35, 1.6, 1.85, 2.1, 2.3]]
            o = tube(pts, r, m, 6)
            if not ink: noink(o)
        lit = (i == 3 and (pull > .05 or ringing > .08)) or (i in (2, 3) and bowing > .5)
        if amp > .008:
            string(amp * sgn, M['glow'], .030, True); string(-amp * sgn * .8, M['glow'], .011, False); string(amp * sgn * .35, M['glow'], .010, False)
        else: string(0, M['glow'] if lit else M['white'], .032, True)
    for x in (-1.0, 1.0): lathe([(.14, 0), (.14, .14)], M['accent'], 16, (x, -.36, .3), RX(math.radians(90)))
    # the bow
    park = V(1.75, -.9, .62)
    centre = park.lerp(V(bow_x, -.55, 1.02), bowing)
    tilt = RY(math.radians(mix(62, 4, bowing)))
    a, b = centre + tilt @ V(-.95, 0, 0), centre + tilt @ V(.95, 0, 0)
    if bowing > .02:
        tube([a + tilt @ V(1.9 * i / 12, 0, .08 + .12 * math.sin(math.pi * i / 12)) for i in range(13)], .060, M['brass'])
        for e, up in ((a, .08), (b, .08)): tube([e, e + tilt @ V(0, 0, up)], .050, M['brass'])
        tube([a, b], .032, M['bone'], 6)
        box(a.lerp(b, .93), (.14, .10, .16), M['dark'], (0, math.radians(mix(62, 4, bowing)), 0))
    grab = lambda k: V(-.62 + .248 * 3 + .30 * k, -.27 - .34 * k, 1.35)
    if u < .09: return path([(0, (.9, -.9, 1.0), False), (.09, grab(0), True)], u)
    if u < .23: return (grab(pull), True)
    if u < .50: return path([(.23, grab(1), False), (.34, (.9, -.8, 1.1), False), (.50, (.9, -.8, 1.1), False)], u)
    hold = b + V(0, -.05, 0)
    if u < .60: return path([(.50, (.9, -.8, 1.1), False), (.60, hold, True)], u)
    if u < .93: return (hold, True)
    return path([(.93, hold, False), (1, (.9, -.9, 1.0), False)], u)


def breath(M, u):
    sq = bump(u, .06, .24, .28, .46) + bump(u, .52, .70, .74, .94)          # 0 open, 1 squeezed
    air = (seg(u, .08, .16) * (1 - seg(u, .28, .36))) + (seg(u, .54, .62) * (1 - seg(u, .74, .84)))
    box((.35, .1, .42), (2.1, .9, .34), M['wood'])
    for i, (h, r) in enumerate(((1.70, .22), (1.38, .19), (1.10, .17), (.86, .15))):
        x = -.4 + .5 * i; top = .92 + h * .85
        lathe([(.06, .58), (r, .92), (r, top)], M['brass'], 24, (x, .1, 0)); lathe([(r + .04, top), (r + .04, top + .06)], M['accent'], 24, (x, .1, 0))
        box((x, .1 - r - .005, 1.08), (r * 1.1, .05, .11), M['glow'] if air > .3 else M['dark'])
        if air > .02:
            for j in range(3):
                f = (u * 6 + j / 3 + i * .13) % 1
                wave((x, .1, top + .12 + .40 * f), r * (.8 + .9 * f), M['white'], .022 * air * (1 - f))
    # a pleated wedge bellows, hinged at its right end
    ang = math.radians(mix(30, 7, sq)); hinge = V(-.72, 0, .22); L = 1.25
    n = 6
    for k in range(n):
        a0, a1 = ang * k / n, ang * (k + 1) / n
        def pt(a, l, y): return hinge + V(-l * math.cos(a), y, l * math.sin(a))
        mid = (a0 + a1) / 2; bulge = 1.09
        v = [pt(a0, 0, -.40), pt(a0, L, -.40), pt(a0, L, .40), pt(a0, 0, .40),
             pt(mid, 0, -.47), pt(mid, L * bulge, -.47), pt(mid, L * bulge, .47), pt(mid, 0, .47),
             pt(a1, 0, -.40), pt(a1, L, -.40), pt(a1, L, .40), pt(a1, 0, .40)]
        f = []
        for b0 in (0, 4):
            f += [(b0 + 0, b0 + 1, b0 + 5, b0 + 4), (b0 + 1, b0 + 2, b0 + 6, b0 + 5), (b0 + 2, b0 + 3, b0 + 7, b0 + 6)]
        add(v, f, M['accent'] if k % 2 else M['leather'])
    d = V(-math.cos(ang), 0, math.sin(ang)); up = V(math.sin(ang), 0, math.cos(ang))
    box(hinge + d * (L * .54) + up * .055, (L * 1.12, 1.0, .11), M['wood2'], (0, ang, 0))
    box(hinge + V(-L * .56, 0, -.06), (L * 1.12, 1.0, .11), M['wood2'])
    knob = hinge + d * (L * .92) + up * .36
    tube([hinge + d * (L * .92) + up * .08, knob], .06, M['iron']); lathe([(.001, -.02), (.15, .03), (.12, .14), (.001, .17)], M['bone'], 16, knob)
    tube([(-.85, 0, .3), (-.62, .1, .42)], .1, M['wood2'])
    return (knob + V(0, -.12, .14), .05 <= u <= .46 or .50 <= u <= .94)


def choir(M, u):
    throat = bump(u, .10, .28, .40, .52)        # stretch
    opened = bump(u, .56, .70, .84, .96)        # mouth
    for idx, (x, y, h, r, lean) in enumerate(((-1.05, .15, 1.30, .46, -.22), (0, .35, 1.75, .56, 0), (1.08, .1, 1.05, .40, .24))):
        late = .03 * abs(idx - 1)
        th = bump(u, .10 + late, .28 + late, .40 + late, .52 + late); op = bump(u, .56 + late, .70 + late, .84 + late, .96)
        sing = .025 * math.sin(TAU * (u * 8 + idx / 3))
        hh = h * (1 + .34 * th + sing); rx = r * (.74 + .48 * op + .06 * th); ry = r * (.50 + .78 * op); waist = 1 - .22 * th
        T = math.radians(12); t = RY(lean) @ RX(T); base = V(x, y, 0)
        lathe([(.34, 0), (.30, .18)], M['wood2'], 24, (x, y, 0))
        n = 40
        def rings_(prof, m, smooth=True, cap=False):
            v, f = [], []
            for a, b_, z in prof: v += [base + t @ V(a * math.cos(TAU * (i + .5) / n), b_ * math.sin(TAU * (i + .5) / n), z) for i in range(n)]
            for j in range(len(prof) - 1): f += [(j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i) for i in range(n)]
            if cap: f += [tuple(range((len(prof) - 1) * n, len(prof) * n))]
            add(v, f, m, smooth)
        outer = [(.09, .09, .12), (.10 * waist, .10 * waist, hh * .40), (.13 * waist, .13 * waist, hh * .58), (.19 * waist, .19 * waist, hh * .72),
                 (mix(.19, rx, .25), mix(.19, ry, .25), hh * .84), (rx * .74, ry * .74, hh * .93), (rx, ry, hh)]
        rings_(outer, M['accent'])
        rings_([(rx - .05, ry - .05, hh - .004), (rx * .62, ry * .62, hh - .09), (rx * .25, ry * .25, hh - .12)], M['leather'])
        rings_([(rx * .25, ry * .25, hh - .12), (.001, .001, hh - .13)], M['dark'], cap=True)
        tube([base + t @ V(rx * math.cos(TAU * i / 48), ry * math.sin(TAU * i / 48), hh) for i in range(48)], .05, M['brass'], 8, True)
        for k, rr in ((.30, .13), (.52, .15)):
            tube([base + t @ V(rr * waist * math.cos(TAU * i / 32), rr * waist * math.sin(TAU * i / 32), hh * k) for i in range(32)], .035, M['brass'], 8, True)
        if op > .25:
            for j in range(2):
                f = (u * 7 + j / 2 + idx / 3) % 1
                wave(base + t @ V(0, 0, hh + .12 + .38 * f), rx * (.7 + .5 * f), M['white'], .018 * op * (1 - f), rot=t)
        if idx == 1: mouth = (base + t @ V(0, 0, hh), base + t @ V(rx, 0, hh))
    if u < .54:
        return (mouth[0], .09 <= u <= .50) if u >= .07 else path([(0, mouth[1], False), (.07, mouth[0], False)], u)
    return path([(.50, mouth[0], False), (.56, mouth[1], True), (1, mouth[1], True)], u) if u < .96 else (mouth[1], False)


def flame_(M, u):
    pos = [(-1.15, .15), (-.38, -.62), (.52, .50), (1.2, -.35)]; base = [.62, .50, .66, .46]
    lv = []
    for k in range(4):
        a = .04 + .24 * k
        lv.append(base[k] + .75 * bump(u, a, a + .08, a + .13, a + .22))
    for k, ((x, y), h) in enumerate(zip(pos, lv)):
        lathe([(.30, 0), (.10, .12), (.09, .55), (.34, .78), (.34, .86)], M['iron'], 16, (x, y, 0), smooth=False)
        fl = 1 + .07 * math.sin(TAU * (u * 11 + k * .27)) + .045 * math.sin(TAU * (u * 17 + k * .61))
        sway = .11 * math.sin(TAU * (u * 7 + k * .4))
        for sc, mm in ((1.0, M['glow']), (.55, M['white'])):
            hh = h * fl * (1 if sc == 1 else .62)
            lathe([(.001, 0), (.13 * sc, .10 * h), (.17 * sc, .24 * hh), (.09 * sc, .56 * hh), (.001, hh)], mm, 20,
                  (x, y - (0 if sc == 1 else .12), .84), RY(sway * (.6 if sc == 1 else .4)))
    for a, b in ((0, 1), (1, 2), (2, 3)):
        p, q = V(*pos[a], .72), V(*pos[b], .72)
        at = lambda s: p.lerp(q, s) + V(0, 0, -.30 * math.sin(math.pi * s))
        noink(tube([at(i / 20) for i in range(21)], .034, M['brass'], 8))
        s = (u * 4) % 1
        lathe([(.001, -.09), (.09, 0), (.001, .09)], M['white'], 8, at(s) + V(0, -.03, 0), smooth=False)
    k = int(clamp((u - .04) // .24, 0, 3)); a = .04 + .24 * k
    def top(j, h): return V(pos[j][0], pos[j][1], .84 + h + .06)
    if u < .04: return path([(0, top(0, base[0]), False), (.04, top(0, base[0]), True)], u)
    if u < a + .22: return (top(k, lv[k]), True)
    j = (k + 1) % 4
    return path([(a + .22, top(k, base[k]), False), (a + .24, top(j, base[j]), False)], min(u, a + .24)) if k < 3 else path([(a + .22, top(3, base[3]), False), (1, top(0, base[0]), False)], u)


def idol(M, u):
    lathe([(.62, 0), (.40, .22), (.16, .42), (.14, .62)], M['dark'], 8, smooth=False)
    c = V(0, 0, 1.65)
    fm = bump(u, .50, .64, .80, .94)
    spin = TAU * u
    def hoop(R, rad, th, m, phase, bead):
        tube([c + R @ V(rad * math.cos(TAU * i / 64), rad * math.sin(TAU * i / 64), 0) for i in range(64)], th, m, 10, True)
        for q in (0, TAU / 3, 2 * TAU / 3):
            lathe([(.001, -.15), (.13, 0), (.001, .15)], bead, 8, c + R @ V(rad * math.cos(q + phase), rad * math.sin(q + phase), 0), smooth=False)
    Ro = RZ(spin * .5 * 0 + math.sin(spin) * .5) @ RY(math.radians(14) - .9 * fm) @ RX(math.radians(72))
    Ri = RZ(-math.sin(spin) * .7) @ RY(math.radians(-24) + .9 * fm) @ RX(math.radians(mix(28, 62, fm)))
    hoop(Ro, 1.16, .085, M['accent'], spin * 2, M['glow'])
    hoop(Ri, .80, .070, M['brass'], -spin * 2, M['white'])
    lathe([(.001, -.40), (.30, -.08), (.001, .46)], M['white'] if fm > .6 else M['bone'], 6, c, RZ(spin), smooth=False)
    g = c + Ro @ V(1.16 * math.cos(-.5), 1.16 * math.sin(-.5), 0)
    rest = V(1.6, -.6, 1.2)
    if u < .42: return (rest, False)
    if u < .50: return path([(.42, rest, False), (.50, g, True)], u)
    if u < .94: return (g, True)
    return path([(.94, g, False), (1, rest, False)], u)


def witness(M, u):
    start = -.80 + .42 * bump(u, .06, .18, .80, .92)
    end = .80 - .40 * bump(u, .24, .36, .62, .74)
    box((0, 0, .22), (2.7, 1.1, .4), M['wood'])
    for x in (-1.12, 1.12): box((x, 0, .68), (.16, .5, .58), M['brass'])
    lathe([(.42, 0), (.42, 2.0)], M['wax'], 48, (-1.0, 0, .9), RY(math.radians(90)))
    turn = TAU * u * 5
    for i in range(16): wave((-.9 + .12 * i, 0, .9), .425, M['bone'] if i % 5 == 0 else M['dark'], .010, rot=RY(math.radians(90)))
    # marks on the wax, so that you can see it turn
    for i in range(22):
        x = -.86 + (i * .618 % 1) * 1.72; a = i * 2.4 + turn
        pts = [V(x + .05 * math.sin(i), .432 * math.cos(a + d), .9 + .432 * math.sin(a + d)) for d in (0, .16, .32)]
        noink(tube(pts, .016, M['glow'] if start < x < end else M['brass'], 6))
    for x in (start, end):
        tube([V(x, .47 * math.cos(TAU * i / 48), .9 + .47 * math.sin(TAU * i / 48)) for i in range(48)], .050, M['accent'], 8, True)
        box((x, 0, 1.42), (.09, .09, .18), M['accent'])
    head = start + (end - start) * ((u * 3) % 1)
    bob = .012 * math.sin(TAU * u * 23)
    tip = V(head, -.02, 1.33 + bob)
    tube([(.2, .62, .42), (.2, .55, 1.70), (head, .25, 1.72), tip + V(0, 0, .12)], .045, M['iron'])
    lathe([(.001, 0), (.11, .16), (.11, .22)], M['glow'], 16, tip)
    axis = RX(math.radians(38)) @ RY(math.radians(34)); h0 = V(.55, .62, 1.55)
    lathe([(.07, 0), (.11, .35), (.28, .70), (.62, .95)], M['brass'], 32, h0, axis, cap=False)
    tube([(.2, .55, 1.55), h0], .06, M['brass'])
    for j in range(2):
        f = (u * 6 + j / 2) % 1
        wave(h0 + axis @ V(0, 0, 1.05 + .4 * f), .4 + .35 * f, M['white'], .018 * (1 - f), rot=axis)
    cr = V(1.5, -.3 * math.cos(turn * .6), .9 + .3 * math.sin(turn * .6))
    tube([(1.2, 0, .9), (1.5, 0, .9), cr], .05, M['iron']); lathe([(.09, 0), (.09, .22)], M['bone'], 16, cr, RY(math.radians(90)))
    sg, eg = V(start, -.2, 1.52), V(end, -.2, 1.52)
    if u < .06: return path([(0, sg, False), (.06, sg, True)], u)
    if u < .20: return (sg, True)
    if u < .24: return path([(.20, sg, False), (.24, eg, True)], u)
    if u < .38: return (eg, True)
    if u < .62: return path([(.38, eg, False), (.50, (1.2, -.7, 1.7), False), (.62, eg, True)], u)
    if u < .76: return (eg, True)
    if u < .80: return path([(.76, eg, False), (.80, sg, True)], u)
    if u < .93: return (sg, True)
    return (sg, False)


def legion(M, u):
    lathe([(1.66, 0), (1.66, .24), (1.56, .30)], M['wood'], 48)
    lathe([(.62, .30), (.62, .44)], M['dark'], 32)
    fam = [M['accent'], M['bone'], M['brass'], M['steel']]
    step = int(u * 4) % 4; v = u * 4 - int(u * 4)
    turn = (int(u * 4) + sm(v / .34)) * (TAU / 4)          # the table is spun a quarter, then rests
    lift = bump(v, .36, .50, .86, .99)
    N = 32
    for i in range(N):
        f = i * 4 // N
        q = TAU * (i + .5 - 4) / N - math.pi / 2 - f * 0 + turn * 1
        # the token that stops at the front is the fourth of its family
        fi = ((i) // 8) % 4
        chosen = (i % 8 == 3) and fi == (-int(u * 4) - 1) % 4
        x, y = 1.34 * math.cos(q), 1.34 * math.sin(q)
        z = .44 + (.46 * lift if chosen else 0); big = 1 + (.75 * lift if chosen else 0)
        lathe([(.095 * big, -.14 * big), (.085 * big, .08 * big), (.04 * big, .14 * big)], fam[fi], 8, (x, y, z), smooth=False)
        lathe([(.001, -.085 * big), (.085 * big, 0), (.001, .085 * big)], fam[fi], 8, (x, y, z + .22 * big), smooth=False)
    pick = (-step - 1) % 4; m = fam[pick]
    if lift > .02:
        q = -math.pi / 2 - TAU * .5 / N
        wave((1.34 * math.cos(q), 1.34 * math.sin(q), .34), .22, M['white'], .034 * lift)
    g = .15 + .85 * lift; spin = TAU * u * 2
    def L(prof, n=6, mm=None): lathe([(max(.001, r * (.4 + .6 * g)), .44 + (h - .44) * g) for r, h in prof], mm or m, n, (0, 0, 0), RZ(spin), smooth=False)
    if pick == 0: L([(.30, .44), (.20, .75), (.13, 1.35)]); L([(.001, 1.30), (.36, 1.72), (.001, 2.30)])
    elif pick == 1: L([(.46, .44), (.38, .62), (.30, 1.20), (.20, 1.55), (.001, 1.66)], 16); L([(.001, 1.66), (.12, 1.80), (.001, 1.95)], 8)
    elif pick == 2:
        for k in range(4): L([(.40 - .07 * k, .44 + .36 * k), (.40 - .07 * k, .70 + .36 * k)], 4)
    else: L([(.20, .44), (.10, .70), (.10, 1.10)]); L([(.001, 1.02), (.34, 1.20), (.46, 1.55), (.34, 1.90), (.001, 2.08)], 12)
    grip = lambda a: V(1.62 * math.cos(a), 1.62 * math.sin(a), .34)
    a0, a1 = math.radians(215), math.radians(305)
    if v < .34: return (grip(mix(a0, a1, sm(v / .34))), True)
    return path([(.34, grip(a1), False), (.55, V(.5, -2.0, .5), False), (.80, V(-.6, -2.0, .5), False), (1, grip(a0), True)], v)


ALL = dict(relic=relic, codex=codex, dust=dust, iron=iron, strings=strings, breath=breath, choir=choir, flame=flame_, idol=idol, witness=witness, legion=legion)


def render(name, i):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
    M = mats(name); dais(M); hand = ALL[name](M, i / NF)
    r = sc.render; r.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 9; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 0
    r.film_transparent = True; r.resolution_x, r.resolution_y = W, H; r.image_settings.file_format = 'PNG'; r.image_settings.color_mode = 'RGBA'; sc.view_settings.view_transform = 'Standard'
    cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = W / PX; co = bpy.data.objects.new('c', cam); sc.collection.objects.link(co); sc.camera = co
    U = Vector((0, math.sin(EL), math.cos(EL))); F = Vector((0, math.cos(EL), -math.sin(EL))); co.location = U * CZ - F * 40; co.rotation_euler = (math.pi / 2 - EL, 0, 0); cam.clip_end = 100
    r.use_freestyle = True; vl = sc.view_layers[0]; vl.use_freestyle = True; fs = vl.freestyle_settings; fs.crease_angle = math.radians(150)
    ls = fs.linesets.new('l') if not fs.linesets else fs.linesets[0]; ls.select_silhouette = True; ls.select_border = True; ls.select_crease = True
    nk = bpy.data.collections.get('noink')
    if nk: ls.select_by_collection = True; ls.collection = nk; ls.collection_negation = 'EXCLUSIVE'
    if not ls.linestyle: ls.linestyle = bpy.data.linestyles.new('s')
    ls.linestyle.thickness = 2.6 * SC; ls.linestyle.color = (.004, .003, .008); r.line_thickness_mode = 'ABSOLUTE'
    r.filepath = f'{OUT}/{name}_{i:03d}.png'; bpy.ops.render.render(write_still=True)
    if hand is None: return None
    p, down = hand
    return [W / 2 + p.x * PX, H / 2 - (p.y * math.sin(EL) + p.z * math.cos(EL) - CZ) * PX, bool(down)]


for spec in (ONLY or list(ALL)):
    n, _, part = spec.partition(':')
    k, of = (int(q) for q in part.split('/')) if part else (0, 1)
    hands = {}
    for i in range(k, NF, of): hands[i] = render(n, i)
    json.dump(hands, open(f'{OUT}/{n}_hands_{k}.json', 'w'))
