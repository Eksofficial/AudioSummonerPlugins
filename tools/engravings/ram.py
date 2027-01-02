# The thing behind Conflagration's fire: a horned skull with a third eye and a mouth full of tentacles, sculpted and lit in Blender,
# then printed as a stippled engraving. The design is ours, made by this script.
#   pip install bpy numpy pillow    then    python -I tools/engravings/ram.py OUTDIR [size] [samples]
# Writes OUTDIR/ram.png (as it stands in the dark) and OUTDIR/ram_ember.png (what the fire lights from below). Both are white with the
# picture in their alpha, so the window tints them.
import bpy, math, random, sys, os, tempfile
import numpy as np
from mathutils import Vector, noise

out = os.path.abspath(sys.argv[1])
SIZE = int(sys.argv[2]) if len(sys.argv) > 2 else 900
SAMPLES = int(sys.argv[3]) if len(sys.argv) > 3 else 64
rnd = random.Random(11)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

def material(name, grey, rough=0.55, spec=0.3):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (grey, grey, grey, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Specular IOR Level'].default_value = spec
    return m
bone_m = material('bone', 0.20, 0.62)
horn_m = material('horn', 0.085, 0.42, 0.45)
flesh_m = material('flesh', 0.075, 0.30, 0.55)
tooth_m = material('tooth', 0.30, 0.40, 0.4)
dark_m = material('dark', 0.0015, 0.9, 0.0)
glow_m = material('glow', 0.5, 0.2, 0.5)       # the eyes: they burn in the fire's pass

def mesh(name, verts, faces, mats, index=None, smooth=True):
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); me.update()
    for m in (mats if isinstance(mats, list) else [mats]): me.materials.append(m)
    for i, p in enumerate(me.polygons):
        p.use_smooth = smooth
        if index: p.material_index = index[i]
    o = bpy.data.objects.new(name, me); scene.collection.objects.link(o); return o

def table(t, tab):
    if t <= tab[0][0]: return tab[0][1]
    for (a, va), (b, vb) in zip(tab, tab[1:]):
        if a <= t <= b:
            k = (t - a) / (b - a); k = k * k * (3 - 2 * k)
            return va + (vb - va) * k
    return tab[-1][1]

def bell(x, z, cx, cz, rx, rz): return math.exp(-(((x - cx) / rx) ** 2 + ((z - cz) / rz) ** 2))

def tube(name, path, radius, mat, ns=12, up=Vector((0, 1, 0))):
    v, f = [], []; n = len(path)
    for i, p in enumerate(path):
        t = (path[min(i + 1, n - 1)] - path[max(i - 1, 0)]).normalized()
        side = up.cross(t)
        if side.length < 1e-4: side = Vector((1, 0, 0))
        side.normalize(); norm = t.cross(side).normalized(); up = norm
        for k in range(ns):
            a = 2 * math.pi * k / ns
            r = radius(i / (n - 1), a)
            v.append(p + side * math.cos(a) * r + norm * math.sin(a) * r)
    for i in range(n - 1):
        for k in range(ns):
            a, b = i * ns + k, i * ns + (k + 1) % ns
            f.append((a, b, b + ns, a + ns))
    f.append(tuple(range(ns - 1, -1, -1))); f.append(tuple((n - 1) * ns + k for k in range(ns)))
    return mesh(name, v, f, mat)

def ball(loc, r, mat, sx=1.0, sy=1.0, sz=1.0, tilt=0.0):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, location=loc, segments=48, ring_count=24)
    o = bpy.context.object; o.scale = (sx, sy, sz); o.rotation_euler = (0, tilt, 0)
    o.data.materials.append(mat); bpy.ops.object.shade_smooth(); return o

# ---------------------------------------------------------------- the skull: rings from the crown down to the teeth; the camera looks along +y
W = [(-0.80, 0.02), (-0.77, 0.14), (-0.66, 0.17), (-0.45, 0.14), (-0.20, 0.20), (0.00, 0.38), (0.14, 0.50), (0.32, 0.43), (0.55, 0.40), (0.74, 0.24), (0.82, 0.02)]
D = [(-0.80, 0.02), (-0.70, 0.17), (-0.40, 0.20), (0.00, 0.34), (0.30, 0.44), (0.70, 0.28), (0.82, 0.02)]
FWD = [(-0.80, -0.44), (-0.45, -0.36), (0.0, -0.18), (0.35, -0.06), (0.82, 0.08)]

def socket(x, z, s):       # < 1 inside the eye hole: a slanted oval, heavier at the outer top
    dx, dz = x - s * 0.245, z - 0.085
    a = s * 0.46; u = dx * math.cos(a) + dz * math.sin(a); v = -dx * math.sin(a) + dz * math.cos(a)
    return (u / 0.135) ** 2 + (v / 0.082) ** 2

def nasal(x, z):           # < 1 inside the nose's two holes
    best = 9.0
    for s in (-1, 1):
        k = (z + 0.52) / 0.17                       # -1 foot, 1 top
        cx = s * (0.022 + 0.035 * max(0.0, -k) )
        best = min(best, ((x - cx) / (0.016 + 0.030 * max(0.0, 1 - (k + 0.35) ** 2))) ** 2 + k ** 2)
    return best

def skull(u, v):
    z = -0.80 + 1.62 * v; a = 2 * math.pi * u
    w, d, f = table(z, W), table(z, D), table(z, FWD)
    x = math.sin(a) * w; y = f - math.cos(a) * d
    front = max(0.0, math.cos(a))
    if front > 0:
        for s in (-1, 1):
            q = socket(x, z, s)
            if q < 1: y += 0.30 * (1 - q) ** 0.35 * front
            y -= 0.075 * math.exp(-((math.sqrt(q) - 1.18) / 0.2) ** 2) * front                 # the socket's bony rim
            y -= 0.10 * bell(x, z, s * 0.22, 0.205 + 0.45 * (abs(x) - 0.22), 0.17, 0.035) * front   # brows drawn down to the middle
            y -= 0.09 * bell(x, z, s * 0.33, -0.08, 0.10, 0.07) * front                        # cheek knuckles
            y += 0.16 * bell(x, z, s * 0.22, -0.22, 0.09, 0.14) * front                        # the starved hollows
            y += 0.04 * bell(x, z, s * 0.075, -0.20, 0.018, 0.30) * front                      # sutures beside the nose
        if nasal(x, z) < 1: y += 0.16 * front
        y -= 0.07 * bell(x, z, 0, -0.16, 0.05, 0.30) * front                                   # the nose's ridge
        y += 0.05 * bell(x, z, 0, 0.62, 0.012, 0.20) * front                                   # the split of the crown
    n = noise.fractal(Vector((x * 7, y * 7, z * 7)), 0.7, 2.0, 5)
    pit = max(0.0, noise.noise(Vector((x * 23, y * 23, z * 23))) - 0.35)
    y += -0.022 * n * front + 0.05 * pit * front
    return Vector((x * (1 + 0.035 * n), y, z))

def sy(x, z):              # the skull's front surface at (x, z)
    w = table(z, W); u = math.asin(max(-1, min(1, x / w))) / (2 * math.pi)
    return skull(u % 1.0, (z + 0.80) / 1.62).y

NU, NV = 420, 460
verts, faces, index = [], [], []
for j in range(NV + 1):
    for i in range(NU): verts.append(skull(i / NU, j / NV))
for j in range(NV):
    for i in range(NU):
        a, b = j * NU + i, j * NU + (i + 1) % NU
        faces.append((a, b, b + NU, a + NU))
        p = verts[a]; front = math.cos(2 * math.pi * i / NU) > 0
        index.append(1 if front and (min(socket(p.x, p.z, -1), socket(p.x, p.z, 1)) < 0.80 or nasal(p.x, p.z) < 0.9) else 0)
mesh('skull', verts, faces, [bone_m, dark_m], index)

# ---- the eyes deep in the sockets
for s in (-1, 1):
    ball((s * 0.235, sy(s * 0.235, 0.085) - 0.10, 0.075), 0.022, glow_m, 1.3, 1.0, 0.8, -s * 0.46)

# ---- the third eye, upright on the brow, its lids of bone
EZ = 0.385
ey = sy(0.0, EZ)
ball((0, ey + 0.035, EZ), 0.085, glow_m, 0.66, 0.8, 1.55)
tube('slit', [Vector((0, ey - 0.040, EZ - 0.105 + 0.21 * i / 16)) for i in range(17)], lambda t, a: 0.002 + 0.016 * math.sin(math.pi * t), dark_m, 10)
for s in (-1, 1):
    lid = [Vector((s * 0.068 * math.sin(math.pi * i / 24), 0, EZ - 0.17 + 0.34 * i / 24)) for i in range(25)]
    lid = [Vector((p.x, sy(p.x, p.z) - 0.035, p.z)) for p in lid]
    tube('lid3', lid, lambda t, a: 0.004 + 0.024 * math.sin(math.pi * t), bone_m, 12)
    for k in range(4):                                   # creases running out from it
        z0 = EZ - 0.09 + 0.06 * k
        path = []
        for i in range(12):
            t = i / 11; x = s * (0.10 + 0.17 * t); z = z0 + (k - 1.4) * 0.07 * t
            path.append(Vector((x, sy(x, z) - 0.003, z)))
        tube('crease', path, lambda t, a: 0.006 * (1 - t), dark_m, 6)

# ---- cracks through the bone
for c in range(16):
    x, z = rnd.uniform(-0.28, 0.28), rnd.uniform(-0.45, 0.72)
    dx, dz = rnd.uniform(-1, 1), rnd.uniform(-1, 1)
    path = []
    for i in range(rnd.randint(8, 22)):
        dx += rnd.uniform(-0.8, 0.8); dz += rnd.uniform(-0.8, 0.8); L = math.hypot(dx, dz) or 1
        x += 0.018 * dx / L; z += 0.018 * dz / L
        if abs(x) > table(z, W) * 0.85 or min(socket(x, z, -1), socket(x, z, 1)) < 1.4 or not -0.7 < z < 0.76: break
        path.append(Vector((x, sy(x, z) - 0.002, z)))
    if len(path) > 4: tube('crack', path, lambda t, a: 0.0048 * (1 - 0.85 * t), dark_m, 5)

# ---- the upper teeth, uneven, with two long ones
for i in range(-6, 7):
    x = i * 0.024 + rnd.uniform(-0.005, 0.005); z = -0.735 - 0.01 * (abs(i) < 3)
    long_ = abs(i) == 4
    ln = (0.17 if long_ else 0.055 + 0.035 * rnd.random()); r = 0.017 if long_ else 0.0115
    y0 = sy(x * 0.8, -0.72) - 0.002
    path = [Vector((x + i * 0.004 * k / 8, y0 - 0.015 * math.sin(math.pi * k / 8), z - ln * k / 8)) for k in range(9)]
    tube('tooth', path, lambda t, a, r=r: r * (1 - t) ** 0.7 + 0.001, tooth_m, 8)
tube('gum', [Vector((-0.16 + 0.32 * i / 24, sy((-0.16 + 0.32 * i / 24) * 0.8, -0.70) + 0.01, -0.715 - 0.012 * math.cos((i / 24 - 0.5) * math.pi))) for i in range(25)],
     lambda t, a: 0.026 * (0.4 + 0.6 * math.sin(math.pi * t)), dark_m, 10)

# ---------------------------------------------------------------- horns: the great curled pair, ringed with years
def curl(s, N=700):
    pts = []
    for i in range(N + 1):
        t = i / N
        a = math.radians(150) - t * math.radians(470)
        r = 0.66 - 0.37 * t
        cx, cz = 0.79 + 0.14 * t, 0.32 - 0.02 * t
        y = 0.02 + 0.42 * math.sin(math.pi * min(1, t * 1.25)) - 0.55 * max(0.0, t - 0.55)
        pts.append(Vector((s * (cx + r * math.cos(a)), y, cz + r * math.sin(a))))
    return pts

def ringed(base, rings, depth, seed):
    def rad(t, a):
        years = t * rings + 1.6 * math.sin(t * 11.0 + seed)
        saw = years - math.floor(years)
        knob = math.exp(-((saw - 0.5) / 0.22) ** 2)
        keel = 1.0 + 0.32 * knob * max(0.0, math.cos(a - 1.2)) ** 3                 # knuckles along one edge
        grain = 1.0 + 0.035 * math.sin(a * 19 + t * 40) + 0.09 * noise.fractal(Vector((t * 30, math.cos(a) * 2.5, math.sin(a) * 2.5 + seed)), 0.8, 2.0, 4)
        return (base * (1 - t) ** 0.8 + 0.006) * (1.0 + depth * (saw ** 0.6 - 0.55)) * keel * grain
    return rad

def bez(p0, p1, p2, p3, n):
    return [p0 * (1 - t) ** 3 + p1 * 3 * t * (1 - t) ** 2 + p2 * 3 * t * t * (1 - t) + p3 * t ** 3 for t in (i / n for i in range(n + 1))]

for s in (-1, 1):
    tube('horn', curl(s), ringed(0.235, 30, 0.30, s), horn_m, 72)
    # a second pair low behind the cheeks, sweeping out and hooking up
    low = bez(Vector((s * 0.30, 0.20, -0.02)), Vector((s * 0.85, 0.05, -0.75)), Vector((s * 1.60, 0.0, -0.55)), Vector((s * 1.48, -0.15, 0.22)), 240)
    tube('hook', low, ringed(0.105, 20, 0.34, s + 3), horn_m, 36)
    # two small ones on the brow
    nub = bez(Vector((s * 0.16, -0.32, 0.55)), Vector((s * 0.20, -0.62, 0.70)), Vector((s * 0.34, -0.55, 0.92)), Vector((s * 0.30, -0.40, 1.08)), 80)
    tube('nub', nub, ringed(0.062, 9, 0.35, s + 7), bone_m, 24)

# ---- spines fanned behind the crown
for i in range(-5, 6):
    a = math.radians(90 + i * 15.5)
    ln = (1.30 if i % 2 == 0 else 1.06) - abs(i) * 0.035
    p0 = Vector((math.cos(a) * 0.34, 0.45, 0.35 + math.sin(a) * 0.34))
    p3 = Vector((math.cos(a) * ln, 0.55, 0.30 + math.sin(a) * ln))
    side = Vector((-math.sin(a), 0, math.cos(a))) * (0.07 if i > 0 else -0.07 if i < 0 else 0.0)
    tube('spine', bez(p0, p0.lerp(p3, 0.35) + side, p0.lerp(p3, 0.7) + side * 0.6, p3, 60),
         lambda t, a, w=0.040 - abs(i) * 0.002: w * (1 - t) ** 1.1 + 0.002, horn_m, 10)

# ---------------------------------------------------------------- the tentacles out of the mouth
def tentacle(s, start, heading, length, thick, turn, curl_, phase):
    p = start.copy(); ang = heading; path = [p.copy()]
    N = 220
    for i in range(1, N + 1):
        t = i / N
        ang += (turn * math.sin(t * 5.0 + phase) + curl_ * t ** 3 * 5.0) * (length / N) * 3.4
        p = p + Vector((math.cos(ang), 0, math.sin(ang))) * (length / N)
        p.y = start.y + 0.10 * math.sin(t * 4.5 + phase * 2) * t - 0.08 * t
        path.append(p.copy())
    def rad(t, a): return (thick * (1 - t) ** 0.9 + 0.005) * (1 + 0.05 * math.sin(t * 160))
    tube('tentacle', path, rad, flesh_m, 20)
    for i in range(10, N - 8, 7):                      # suckers along the side that shows
        t = i / N; d = (path[i + 1] - path[i - 1]).normalized()
        across = Vector((-d.z, 0, d.x)) * (1 if curl_ > 0 else -1)
        r = rad(t, 0)
        c = path[i] + across * r * 0.55 + Vector((0, -r * 0.80, 0))
        ball(c, r * 0.36, bone_m, 1.0, 0.5, 1.0); ball(c + Vector((0, -r * 0.16, 0)), r * 0.17, dark_m)

rad_ = math.radians
for s in (-1, 1):
    mx = lambda h, s=s: h if s > 0 else math.pi - h
    tentacle(s, Vector((s * 0.045, -0.44, -0.74)), mx(rad_(-82)), 0.86, 0.066, s * 0.75, s * 0.9, 0.4 + s * 0.2)
    tentacle(s, Vector((s * 0.085, -0.36, -0.72)), mx(rad_(-52)), 0.92, 0.060, -s * 0.85, s * 1.15, 1.7)
    tentacle(s, Vector((s * 0.11, -0.22, -0.66)), mx(rad_(-22)), 1.05, 0.055, s * 0.9, s * 1.25, 3.1 + s * 0.3)
    tentacle(s, Vector((s * 0.12, 0.10, -0.52)), mx(rad_(-2)), 0.82, 0.040, -s * 1.1, s * 1.5, 4.4)
tentacle(1, Vector((0.0, -0.46, -0.73)), rad_(-94), 0.62, 0.048, 1.3, -1.2, 2.2)

# ---------------------------------------------------------------- light and camera
world = bpy.data.worlds.new('w'); scene.world = world; world.use_nodes = True
bg = world.node_tree.nodes['Background']; bg.inputs['Color'].default_value = (0.012, 0.012, 0.012, 1)
def sun(direction, power, angle=6.0):
    l = bpy.data.lights.new('l', 'SUN'); l.energy = power; l.angle = math.radians(angle)
    o = bpy.data.objects.new('l', l); scene.collection.objects.link(o)
    o.rotation_euler = Vector(direction).normalized().to_track_quat('-Z', 'Y').to_euler()
    return o
cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = 3.45
co = bpy.data.objects.new('c', cam); scene.collection.objects.link(co); scene.camera = co
co.location = (0, -10, -0.14); co.rotation_euler = (math.radians(90), 0, 0)
scene.render.engine = 'CYCLES'; scene.cycles.samples = SAMPLES; scene.cycles.device = 'CPU'; scene.cycles.use_denoising = True
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = SIZE * 2
scene.view_settings.view_transform = 'Standard'
scene.render.image_settings.file_format = 'PNG'; scene.render.image_settings.color_mode = 'RGBA'

from PIL import Image, ImageFilter
def shot(name):
    raw = os.path.join(tempfile.gettempdir(), name); scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    a = np.asarray(Image.open(raw).convert('RGBA')).astype(np.float32) / 255.0
    return a[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32), a[..., 3]

def blur(x, r): return np.asarray(Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))).astype(np.float32) / 255.0

# the print: tone laid on in stipple, with the edges drawn in
def engrave(lum, alpha, gain, edges, file):
    big = lum.shape[0]
    local = blur(lum, big / 200)
    tone = np.clip((lum + (lum - local) * 1.5 - 0.012) * gain, 0, 1) ** 0.92
    g = np.random.default_rng(5).random((SIZE, SIZE)).astype(np.float32)          # one dot to a pixel of the finished picture
    g = np.asarray(Image.fromarray((g * 255).astype(np.uint8)).resize((big, big), Image.BICUBIC)).astype(np.float32) / 255.0
    dots = np.clip((tone - g) * 3.0 + 0.5, 0, 1)
    gy, gx = np.gradient(blur(lum, 1.4) + blur(alpha, 1.4) * 0.35)
    edge = np.clip(np.hypot(gx, gy) * 7.0 - 0.10, 0, 1) * edges
    ink = np.clip(tone * 0.58 + dots * 0.42 * np.clip(tone * 3, 0, 1) + edge * 0.35, 0, 1) * alpha
    yy = np.mgrid[0:big, 0:big][0].astype(np.float32)
    ink *= np.clip((big * 0.985 - yy) / (big * 0.10), 0, 1)
    res = Image.fromarray((ink * 255).astype(np.uint8)).resize((SIZE, SIZE), Image.LANCZOS)
    path = os.path.join(out, file)
    Image.merge('LA', (Image.new('L', res.size, 255), res)).save(path, optimize=True)
    print('written', path, os.path.getsize(path))

os.makedirs(out, exist_ok=True)
# in the dark: one hard light from high on the left, rims from behind
lamps = [sun((0.50, 0.55, -0.66), 3.4, 4), sun((-0.90, 0.40, -0.10), 0.7, 20), sun((0.85, -0.50, -0.30), 3.2), sun((-0.85, -0.50, -0.30), 3.2)]
engrave(*shot('thing.png'), 1.45, 1.0, 'ram.png')
# in the fire: lit from under, and the eyes burn
for l in lamps: bpy.data.objects.remove(l)
bg.inputs['Color'].default_value = (0, 0, 0, 1)
sun((0.25, 0.55, 0.80), 5.0, 8); sun((-0.75, -0.25, 0.60), 3.0); sun((0.75, -0.25, 0.60), 3.0)
b = glow_m.node_tree.nodes['Principled BSDF']
b.inputs['Emission Color'].default_value = (1, 1, 1, 1); b.inputs['Emission Strength'].default_value = 1.3
engrave(*shot('thing_ember.png'), 1.35, 0.5, 'ram_ember.png')
