# The ram behind Conflagration's fire: sculpted and lit in Blender, then printed as an engraving. The picture is ours, made by this script.
#   pip install bpy numpy pillow    then    python -I tools/engravings/ram.py OUT.png [size] [samples]
# OUT.png is white with the engraving in its alpha, so the window can tint it for Dark or Light.
import bpy, math, random, sys, os, tempfile
import numpy as np
from mathutils import Vector, noise

out = os.path.abspath(sys.argv[1])
SIZE = int(sys.argv[2]) if len(sys.argv) > 2 else 900
SAMPLES = int(sys.argv[3]) if len(sys.argv) > 3 else 64
rnd = random.Random(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

def material(name, grey, rough=0.55, spec=0.3):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (grey, grey, grey, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Specular IOR Level'].default_value = spec
    return m
horn_m, head_m, fur_m, dark_m = material('horn', 0.17, 0.38, 0.5), material('head', 0.035, 0.8), material('fur', 0.095, 0.45, 0.35), material('dark', 0.006, 0.15, 0.6)

def mesh(name, verts, faces, mat, smooth=True):
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); me.update()
    for p in me.polygons: p.use_smooth = smooth
    o = bpy.data.objects.new(name, me); scene.collection.objects.link(o); me.materials.append(mat); return o

def lerp_table(t, tab):
    for (a, va), (b, vb) in zip(tab, tab[1:]):
        if a <= t <= b:
            k = (t - a) / (b - a); k = k * k * (3 - 2 * k)
            return va + (vb - va) * k
    return tab[-1][1] if t > tab[-1][0] else tab[0][1]

def bell(x, z, cx, cz, rx, rz): return math.exp(-(((x - cx) / rx) ** 2 + ((z - cz) / rz) ** 2))

# ---- the head: rings from the poll down to the muzzle (z), the camera looks along +y
Z = [(-1.02, 0.02), (-0.99, 0.17), (-0.90, 0.27), (-0.72, 0.28), (-0.45, 0.25), (-0.15, 0.33), (0.12, 0.47), (0.36, 0.49), (0.60, 0.40), (0.76, 0.22), (0.82, 0.02)]
zs = [z for z, _ in Z]; W = Z
D = [(-1.02, 0.02), (-0.90, 0.30), (-0.60, 0.33), (-0.10, 0.40), (0.35, 0.46), (0.70, 0.30), (0.82, 0.02)]
FWD = [(-1.02, -0.36), (-0.85, -0.44), (-0.45, -0.34), (0.0, -0.20), (0.35, -0.08), (0.82, 0.08)]   # the muzzle comes toward us
NU, NV = 260, 300
verts, faces = [], []
def head_point(u, v):
    z = -1.02 + 1.84 * v; a = 2 * math.pi * u
    w, d, f = lerp_table(z, W), lerp_table(z, D), lerp_table(z, FWD)
    x = math.sin(a) * w; y = f - math.cos(a) * d
    front = max(0.0, math.cos(a))
    if front > 0:
        for s in (-1, 1):
            y += 0.15 * bell(x, z, s * 0.235, 0.14, 0.095, 0.075) * front          # eye sockets
            y -= 0.11 * bell(x, z, s * 0.23, 0.26, 0.15, 0.055) * front            # brows
            y -= 0.04 * bell(x, z, s * 0.27, -0.08, 0.09, 0.16) * front            # cheek bones
            y += 0.13 * bell(x, z, s * 0.105 + s * 0.35 * (z + 0.80), -0.80, 0.035, 0.07) * front   # nostrils
            y += 0.03 * bell(x, z, s * 0.14, -0.42, 0.04, 0.30) * front            # the furrow beside the nose
        y -= 0.075 * bell(x, z, 0, -0.35, 0.07, 0.55) * front                      # the ridge of the nose
        y += 0.05 * bell(x, z, 0, -0.90, 0.014, 0.08) * front                      # the split of the lip
        y += 0.05 * bell(x, z, 0, -0.945, 0.17, 0.014) * front                     # the mouth
    n = noise.fractal(Vector((x * 9, y * 9, z * 5)), 0.6, 2.0, 4)
    k = 0.012 if z > -0.7 else 0.005
    return Vector((x * (1 + k * n * 2), y - k * n, z))
for j in range(NV + 1):
    for i in range(NU): verts.append(head_point(i / NU, j / NV))
for j in range(NV):
    for i in range(NU):
        a, b = j * NU + i, j * NU + (i + 1) % NU
        faces.append((a, b, b + NU, a + NU))
mesh('head', verts, faces, head_m)

# ---- eyes: a glossy ball, a level bar of a pupil, two lids
def tube(name, path, radius, mat, ns=10, wobble=None):
    v, f = [], []; up = Vector((0, 1, 0))
    n = len(path)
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
def surface_y(x, z):
    best = 10.0
    w = lerp_table(z, W)
    u = math.asin(max(-1, min(1, x / w))) / (2 * math.pi)
    return head_point(u % 1.0, (z + 1.02) / 1.84).y
eye_m = material('eye', 0.55, 0.06, 1.0)
for s in (-1, 1):
    ex, ez = s * 0.235, 0.14; ey = surface_y(ex, ez)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.098, location=(ex, ey + 0.050, ez), segments=48, ring_count=24)
    o = bpy.context.object; o.data.materials.append(eye_m); bpy.ops.object.shade_smooth()
    tube('pupil', [Vector((ex - 0.062 + 0.124 * i / 12, ey - 0.052, ez)) for i in range(13)], lambda t, a: 0.026 * math.sin(math.pi * (0.1 + 0.8 * t)), dark_m)
    for up_, rr in ((1, 0.026), (-1, 0.018)):
        lid = [Vector((ex - 0.128 + 0.256 * i / 24, ey - 0.022 - 0.045 * math.sin(math.pi * i / 24), ez + up_ * 0.076 * math.sin(math.pi * i / 24) + s * (i / 24 - 0.5) * 0.04)) for i in range(25)]
        tube('lid', lid, lambda t, a: rr * (0.35 + 0.65 * math.sin(math.pi * t)), head_m)

# ---- the ears, out and down
for s in (-1, 1):
    root, tip = Vector((s * 0.40, 0.04, 0.30)), Vector((s * 0.86, -0.08, 0.00))
    path = [root.lerp(tip, i / 30) + Vector((0, 0, 0.07 * math.sin(math.pi * i / 30))) for i in range(31)]
    tube('ear', path, lambda t, a: (0.115 * math.sin(math.pi * (0.12 + 0.88 * t)) + 0.004) * (1.0 - 0.62 * abs(math.cos(a))), fur_m, 24)

# ---- the horns: up from the brow, out, round behind and down, curling forward to the tip, ringed with their years
def horn_path(s, N=620):
    pts = []
    for i in range(N + 1):
        t = i / N
        a = math.radians(152) - t * math.radians(465)
        r = 0.66 - 0.36 * t
        cx, cz = 0.80 + 0.14 * t, 0.30 - 0.02 * t
        x = cx + r * math.cos(a); z = cz + r * math.sin(a)
        y = -0.02 + 0.42 * math.sin(math.pi * min(1, t * 1.25)) - 0.55 * max(0.0, t - 0.55)
        pts.append(Vector((s * x, y, z)))
    return pts
for s in (-1, 1):
    def rad(t, a, s=s):
        base = 0.255 * (1 - t) ** 0.85 + 0.012
        years = t * 34 + 1.4 * math.sin(t * 9.0)
        saw = years - math.floor(years)
        ridge = 1.0 + 0.24 * (saw ** 0.5) * (1 - 0.5 * t) - 0.13
        grain = 1.0 + 0.045 * math.sin(a * 21 + t * 30) + 0.035 * noise.noise(Vector((t * 40, math.cos(a) * 3, math.sin(a) * 3 + s)))
        keel = 1.0 + 0.16 * max(0.0, math.cos(a - 0.9)) ** 4
        return base * ridge * grain * keel
    tube('horn', horn_path(s), rad, horn_m, 64)

# ---- fur, hair by hair
def strands(name, items, thick, mat):
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '3D'; cu.bevel_depth = thick; cu.bevel_resolution = 0; cu.use_fill_caps = False
    for pts in items:
        sp = cu.splines.new('POLY'); sp.points.add(len(pts) - 1)
        for i, p in enumerate(pts):
            sp.points[i].co = (p.x, p.y, p.z, 1); sp.points[i].radius = 1.0 - 0.92 * i / (len(pts) - 1)
    o = bpy.data.objects.new(name, cu); scene.collection.objects.link(o); cu.materials.append(mat); return o
fur = []
for s in (-1, 1):
    pts = []
    for i in range(20):
        t = i / 19; x = s * (0.035 + 0.125 * t); z = -0.86 + 0.13 * t ** 0.7
        pts.append(Vector((x, surface_y(x, z) - 0.012, z)))
    tube('nostril', pts, lambda t, a: 0.006 + 0.032 * math.sin(math.pi * t) ** 0.8, dark_m, 12)
    tube('rim', [p + Vector((0, -0.006, 0.040)) for p in pts], lambda t, a: 0.012 * math.sin(math.pi * (0.1 + 0.8 * t)), horn_m, 8)
    mouth = [(s * 0.16 * i / 19, -0.955 + 0.045 * (i / 19) ** 2) for i in range(20)]
    tube('mouth', [Vector((x, surface_y(x, z) - 0.012, z)) for x, z in mouth], lambda t, a: 0.012 * (1 - 0.6 * t), dark_m, 8)
while len(fur) < 15000:
    u, v = rnd.random(), rnd.random()
    p = head_point(u, v); x, z = p.x, p.z
    if math.cos(2 * math.pi * u) < -0.15: continue
    if any(bell(x, z, s * 0.235, 0.14, 0.15, 0.115) > 0.28 for s in (-1, 1)): continue
    if z < -0.70 and rnd.random() < 0.85: continue
    q = head_point(u, min(1, v + 0.004)); r = head_point((u + 0.004) % 1, v)
    nrm = (r - p).cross(q - p)
    if nrm.length < 1e-9: continue
    nrm.normalize()
    if nrm.dot(Vector((p.x, p.y - lerp_table(z, FWD), 0))) < 0: nrm = -nrm
    flow = Vector((x * 0.9 + (0.5 if x > 0 else -0.5) * max(0, z), 0, -1.0 + 0.5 * bell(x, z, 0, 0.5, 0.2, 0.2) * 3)).normalized()
    ln = (0.028 if z < -0.62 else 0.055 + 0.07 * max(0, z - 0.25)) * (0.6 + rnd.random())
    mid = p + nrm * ln * 0.28 + flow * ln * 0.55; end = p + nrm * ln * 0.30 + flow * ln * (1.05 + 0.2 * rnd.random())
    fur.append([p, mid, end])
strands('fur', fur, 0.0028, fur_m)
beard = []
for i in range(1500):
    x = rnd.gauss(0, 0.095)
    if abs(x) > 0.24: continue
    z0 = -0.98 + rnd.random() * 0.13; p = Vector((x, -0.22 - rnd.random() * 0.22, z0))
    ln = (0.20 + 0.52 * rnd.random()) * max(0.25, 1 - abs(x) * 3.6)
    sway = rnd.uniform(-0.05, 0.05)
    beard.append([p + Vector((sway * math.sin(k / 5 * 3) + x * 0.15 * k / 5 - x * 0.5 * (k / 5) ** 2, -0.03 * math.sin(math.pi * k / 5), -ln * k / 5)) for k in range(6)])
strands('beard', beard, 0.0032, fur_m)
ruff = []
for i in range(2600):
    s = 1 if i % 2 else -1
    p = Vector((s * (0.22 + 0.22 * rnd.random()), 0.15 + 0.2 * rnd.random(), -0.35 + 0.75 * rnd.random()))
    ln = 0.18 + 0.25 * rnd.random()
    ruff.append([p, p + Vector((s * ln * 0.35, 0, -ln * 0.45)), p + Vector((s * ln * 0.5, 0, -ln))])
strands('ruff', ruff, 0.003, fur_m)

# ---- light, camera
world = bpy.data.worlds.new('w'); scene.world = world; world.use_nodes = True
world.node_tree.nodes['Background'].inputs['Color'].default_value = (0.02, 0.02, 0.02, 1)
def sun(direction, power, angle=8.0):
    l = bpy.data.lights.new('l', 'SUN'); l.energy = power; l.angle = math.radians(angle)
    o = bpy.data.objects.new('l', l); scene.collection.objects.link(o)
    o.rotation_euler = Vector(direction).normalized().to_track_quat('-Z', 'Y').to_euler()
sun((0.55, 0.55, -0.62), 3.6, 4)          # from above and in front, a little to the left
sun((-0.9, 0.35, -0.15), 1.1, 20)      # a weak fill from the right
sun((0.85, -0.5, -0.35), 4.0)          # rims from behind
sun((-0.85, -0.5, -0.35), 4.0)
cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = 3.45
co = bpy.data.objects.new('c', cam); scene.collection.objects.link(co); scene.camera = co
co.location = (0, -10, -0.14); co.rotation_euler = (math.radians(90), 0, 0)
scene.render.engine = 'CYCLES'; scene.cycles.samples = SAMPLES; scene.cycles.device = 'CPU'; scene.cycles.use_denoising = True
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = SIZE * 2
scene.view_settings.view_transform = 'Standard'
scene.render.image_settings.file_format = 'PNG'; scene.render.image_settings.color_mode = 'RGBA'
raw = os.path.join(tempfile.gettempdir(), 'ram_raw.png'); scene.render.filepath = raw
bpy.ops.render.render(write_still=True)

# ---- the print: tone cut into ruled lines that bend round the form, with the edges drawn in
from PIL import Image, ImageFilter
im = Image.open(raw).convert('RGBA'); big = im.size[0]
a = np.asarray(im).astype(np.float32) / 255.0
alpha = a[..., 3]
lum = a[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32)
def blur(x, r): return np.asarray(Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))).astype(np.float32) / 255.0
local = blur(lum, big / 220)
tone = np.clip((lum + (lum - local) * 1.7 - 0.02) * 1.5, 0, 1) ** 1.0          # more bite in the ridges and the hairs
yy, xx = np.mgrid[0:big, 0:big].astype(np.float32)
period = big / 190.0
phase = (yy + blur(lum, big / 60) * period * 4.5 + blur(alpha, big / 40) * period * 2.0) / period
tri = np.abs((phase % 1.0) - 0.5) * 2.0                                            # 0 on a line, 1 between two
lines = np.clip((tone * 1.25 - tri) * 3.0 + 0.5, 0, 1)
gy, gx = np.gradient(blur(lum, 1.4) + blur(alpha, 1.4) * 0.5)
edge = np.clip(np.hypot(gx, gy) * 6.5 - 0.08, 0, 1)
ink = np.clip(lines * 0.62 + tone * 0.38 + edge * 0.45, 0, 1) * alpha
h, w = ink.shape
fade = np.clip((big * 0.97 - yy) / (big * 0.16), 0, 1)                              # the beard goes into the dark
ink *= fade
res = Image.fromarray((ink * 255).astype(np.uint8)).resize((SIZE, SIZE), Image.LANCZOS)
white = Image.new('L', res.size, 255)
Image.merge('LA', (white, res)).save(out, optimize=True)
print('written', out, os.path.getsize(out))
