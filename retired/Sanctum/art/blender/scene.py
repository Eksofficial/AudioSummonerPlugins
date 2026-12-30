"""Build and render one Sanctum faceplate in Blender (python3.13 + bpy). 1 BU = 1 mm; the plate faces +z."""
import hashlib, bpy, math, os, sys, time
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.dirname(HERE))
import bparts as P, maps as M, sart as S, sigils as G
from PIL import Image, ImageDraw
mm, L, pt = P.mm, P.L, None
import specs6
pt = specs6.pt
HDRI = os.path.join(bpy.utils.system_resource("DATAFILES"), "studiolights", "world", "interior.exr")   # (wherever pip put bpy)

LIT = None      # export: None = as specified, 0 = every lamp and flame dark, 1 = all lit
def lit_of(c, key="lit"): return c.get(key, 0) if LIT is None else LIT

# ---------------- materials ----------------
def MAT(name):
    T = {
        "iron": ("iron", (0.055, 0.050, 0.046), {}), "blackiron": ("iron", (0.030, 0.027, 0.025), {}),
        "brass": ("brass", (0.62, 0.43, 0.17), {}), "brass_dark": ("brass", (0.42, 0.29, 0.11), {}), "brass_bright": ("brass", (0.80, 0.58, 0.25), {}),
        "copper": ("brass", (0.60, 0.27, 0.13), {}), "pewter": ("steel", (0.30, 0.30, 0.28), {}), "steel": ("steel", (0.55, 0.55, 0.53), {}),
        "bone": ("bone", (0.60, 0.52, 0.38), dict(sss=0.25, sss_col=(1.0, 0.6, 0.35))),
        "porcelain": ("porcelain", (0.66, 0.63, 0.56), dict(coat=0.5, sss=0.1)),
        "bakelite": ("bakelite", (0.022, 0.016, 0.012), dict(coat=0.25, coat_rough=0.35)),
        "bakelite_red": ("bakelite", (0.11, 0.018, 0.012), dict(coat=0.25, coat_rough=0.35)),
        "wax_red": ("wax", (0.22, 0.018, 0.012), dict(sss=0.35, sss_col=(1.0, 0.25, 0.15))),
        "wax_candle": ("wax", (0.60, 0.52, 0.38), dict(sss=0.6, sss_col=(1.0, 0.6, 0.3))),
        "leather": ("leather", (0.085, 0.045, 0.022), {}), "velvet": ("velvet", (0.05, 0.006, 0.01), {}),
        "walnut": ("lacquer", (0.10, 0.05, 0.025), dict(coat=0.4)), "black": ("bakelite", (0.012, 0.011, 0.010), {}),
        "thread": ("velvet", (0.45, 0.38, 0.26), {}), "tape": ("lacquer", (0.035, 0.022, 0.014), {}),
    }
    fam, col, kw = T[name]
    return P.mat(name, fam, col, seed=abs(hash(name)) % 1000, **dict(kw))

_E = {}
def emissive(name, col, strength, base=(0.02, 0.01, 0.01), glassy=True):
    key = (name, round(strength, 3))
    if key in _E: return _E[key]
    m = bpy.data.materials.new(name); nt, b, out = P._nodes(m)
    b.inputs["Base Color"].default_value = (*base, 1); b.inputs["Roughness"].default_value = 0.12
    b.inputs["Coat Weight"].default_value = 1.0 if glassy else 0.0; b.inputs["Coat Roughness"].default_value = 0.05
    b.inputs["Emission Color"].default_value = (*col, 1); b.inputs["Emission Strength"].default_value = strength
    _E[key] = m; return m

# ---------------- scene ----------------
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    P._MATS.clear(); _E.clear()
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"
    sc.render.resolution_x, sc.render.resolution_y = M.PW, M.PH
    sc.render.film_transparent = True
    sc.view_settings.view_transform = "AgX"
    sc.cycles.use_denoising = True; sc.cycles.denoiser = "OPENIMAGEDENOISE"
    sc.cycles.use_adaptive_sampling = True; sc.cycles.adaptive_threshold = 0.02
    sc.cycles.sample_clamp_indirect = 3.0; sc.cycles.max_bounces = 8; sc.cycles.transmission_bounces = 8
    sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False
    sc.render.threads_mode = "AUTO"
    cam = bpy.data.cameras.new("cam"); cam.type = "ORTHO"; cam.ortho_scale = M.PH / M.PX; cam.clip_end = 2000
    co = bpy.data.objects.new("cam", cam); co.location = (0, 0, 400); sc.collection.objects.link(co); sc.camera = co
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; nt = w.node_tree
    bg = nt.nodes["Background"]; env = nt.nodes.new("ShaderNodeTexEnvironment"); env.image = bpy.data.images.load(HDRI)
    nt.links.new(env.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = float(os.environ.get("HDRI_S", 0.12))
    tgt = bpy.data.objects.new("tgt", None); tgt.location = (0, 12, 0); sc.collection.objects.link(tgt)
    li = bpy.data.lights.new("key", "SPOT"); li.energy = float(os.environ.get("KEY", 3.2e7)); li.color = (1.0, 0.80, 0.58); li.shadow_soft_size = 22
    li.spot_size = math.radians(float(os.environ.get("SPOT", 12.5))); li.spot_blend = 1.0
    lo = bpy.data.objects.new("key", li); lo.location = (-230, 330, 430); sc.collection.objects.link(lo)
    from mathutils import Vector
    lo.rotation_mode = "QUATERNION"; lo.rotation_quaternion = (Vector(tgt.location) - Vector(lo.location)).to_track_quat("-Z", "Y")
    return sc

def at(o, x, y, z=0.0, rot=0.0):
    cx, cy = mm(x, y); o.location = (cx, cy, z); o.rotation_euler[2] = rot; return o

def ang(a): return -math.radians(a)          # clockwise degrees from 12 o'clock -> blender z rotation

# ---------------- controls ----------------
KN = {   # style: (body, top, pointer, kind)
    "iron_knurl": ("iron", "iron", "brass_bright", "skirt_knurl"), "iron_big": ("blackiron", "blackiron", "brass_bright", "skirt_knurl"),
    "bakelite": ("bakelite", "brass_dark", "bone", "dome_flute"), "bakelite_red": ("bakelite_red", "brass_dark", "bone", "dome_flute"),
    "bone": ("bone", "bone", "black", "dome_flute"), "porcelain": ("porcelain", "porcelain", "black", "dial"),
    "pewter": ("pewter", "pewter", "black", "skirt_flute"), "brass_flute": ("brass", "brass", "black", "skirt_flute"),
    "copper": ("copper", "copper", "bone", "skirt_knurl"), "walnut_brass": ("walnut", "brass", "brass_bright", "dome_flute"),
    "seal_wax": ("wax_red", "wax_red", "brass_bright", "seal"),
}

def knurl(n, amp, zmin):
    def f(th, r, z):
        w = np.abs(((th * n / (2 * np.pi)) % 1.0) - 0.5) * 2 - 0.5
        return amp * w * np.clip((z - zmin) * 8, 0, 1) * (r > 0.3 * r.max())
    return f
def flutes(n, amp, zmin, zmax=1e9):
    def f(th, r, z): return -amp * np.clip(np.cos(th * n), 0, 1) ** 0.6 * np.clip((z - zmin) * 6, 0, 1) * np.clip((zmax - z) * 6, 0, 1) * (r > 0.3 * r.max())
    return f

def knob(c):
    R = L(c["r"]); body, top, pm, kind = KN[c["style"]]
    H = min(0.95 * R, 6.5) if kind != "dial" else 5.0
    parts = []
    if kind == "skirt_knurl":
        prof = [(0, H), (0.50 * R, H), (0.62 * R, H - 0.05 * R), (0.68 * R, H - 0.16 * R), (0.70 * R, 0.52 * H), (0.88 * R, 0.42 * H), (R, 0.30 * H), (R, 0.04), (0.96 * R, 0)]
        b = P.lathe("knob", prof, 360, MAT(body), mod=knurl(max(24, int(R * 9)), 0.035 * R, 0.55 * H))
        cap = P.lathe("cap", [(0, H + 0.12 * R), (0.35 * R, H + 0.08 * R), (0.48 * R, H + 0.01), (0.5 * R, H - 0.02)], 96, MAT(top))
        parts += [b, cap]
        ptr = P.box("ptr", 0.05 * R, 0.30 * R, 0.08 * R, (0, 0.72 * R, 0.36 * H + 0.02 * R), MAT(pm), 0.015)
        ptr.rotation_euler[0] = 0.35; parts.append(ptr)
        parts.append(P.box("ptr2", 0.045 * R, 0.36 * R, 0.05 * R, (0, 0.18 * R + 0.18 * R, H + 0.06 * R), MAT(pm), 0.012))
    elif kind == "skirt_flute":
        prof = [(0, H), (0.55 * R, H), (0.66 * R, H - 0.06 * R), (0.70 * R, 0.55 * H), (0.82 * R, 0.45 * H), (R, 0.22 * H), (R, 0.03), (0.96 * R, 0)]
        b = P.lathe("knob", prof, 256, MAT(body), mod=flutes(16, 0.06 * R, 0.55 * H)); parts.append(b)
        parts.append(P.box("ptr", 0.06 * R, 0.5 * R, 0.04 * R, (0, 0.3 * R, H + 0.005), MAT(pm), 0.01))
        parts.append(P.box("ptr2", 0.06 * R, 0.2 * R, 0.1 * R, (0, 0.88 * R, 0.24 * H), MAT(pm), 0.01))
    elif kind == "dome_flute":
        prof = [(0, H), (0.38 * R, 0.98 * H), (0.68 * R, 0.88 * H), (0.86 * R, 0.66 * H), (R, 0.32 * H), (R, 0.04), (0.96 * R, 0)]
        b = P.lathe("knob", prof, 256, MAT(body), mod=flutes(12 if R > 3 else 9, 0.07 * R, 0.1 * H, 0.85 * H)); parts.append(b)
        if top != body:
            parts.append(P.lathe("cap", [(0, H + 0.06 * R), (0.30 * R, H + 0.04 * R), (0.36 * R, H - 0.02 * R), (0.37 * R, H - 0.15 * R)], 96, MAT(top)))
        parts.append(P.box("ptr", 0.07 * R, 0.42 * R, 0.08 * R, (0, 0.62 * R, 0.80 * H), MAT(pm), 0.015))
        parts[-1].rotation_euler[0] = -0.45
    elif kind == "dial":     # Apse's porcelain decay dial on a pewter skirt
        skirt = P.lathe("skirt", [(0.80 * R, 1.6), (0.9 * R, 1.5), (R, 0.9), (R, 0.04), (0.97 * R, 0)], 360, MAT("pewter"), mod=flutes(48, 0.02 * R, 0.4))
        dome = P.lathe("dial", [(0, H), (0.45 * R, 0.97 * H), (0.70 * R, 0.86 * H), (0.80 * R, 0.66 * H), (0.84 * R, 0.4 * H), (0.84 * R, 1.3), (0.8 * R, 1.2)], 256, MAT(body), mod=flutes(24, 0.025 * R, 1.5, 0.75 * H))
        parts += [skirt, dome]
        parts.append(P.box("ptr", 0.035 * R, 0.30 * R, 0.08 * R, (0, 0.58 * R, 0.80 * H), MAT("black"), 0.01)); parts[-1].rotation_euler[0] = -0.35
        parts.append(P.lathe("jewel", [(0, H + 0.25), (0.08 * R, H + 0.15), (0.1 * R, H - 0.05)], 12, emissive("ghost", (0.55, 0.7, 1.0), 2.0, (0.1, 0.12, 0.15))))
    elif kind == "seal":
        rng = np.random.RandomState(7)
        ph = rng.uniform(0, 6, 5)
        def wob(th, r, z): return R * (0.04 * np.sin(3 * th + ph[0]) + 0.03 * np.sin(5 * th + ph[1]) + 0.02 * np.sin(9 * th + ph[2])) * (r > 0.5 * R)
        prof = [(0, 0.62 * H), (0.6 * R, 0.62 * H), (0.70 * R, 0.66 * H), (0.78 * R, 0.62 * H), (0.9 * R, 0.5 * H), (R, 0.25 * H), (1.02 * R, 0.03), (0.98 * R, 0)]
        b = P.lathe("seal", prof, 256, MAT(body), mod=wob); parts.append(b)
        # stamped padlock in the flat top (a pressed impression)
        n = 140; m, _ = G.sigil_mask("padlock", n, n, n / 2, n / 2, n * 0.30, S.Rng(5))
        m = S.blur(np.clip(m, 0, 1), 0.8)
        yy, xx = np.mgrid[0:n, 0:n]; inside = np.hypot(xx - n / 2 + 0.5, yy - n / 2 + 0.5) < n / 2 - 1
        ring = (np.abs(np.hypot(xx - n / 2, yy - n / 2) - n * 0.42) < 1.6).astype(float)
        g = grid("stamp", -0.6 * R, 0.6 * R, -0.6 * R, 0.6 * R, 0.62 * H + 0.02 - 0.22 * np.clip(m + ring, 0, 1), inside, MAT(body)); parts.append(g)
        parts.append(P.lathe("leaf", [(0, 0.5 * H + 0.1), (0.07 * R, 0.5 * H + 0.05), (0.08 * R, 0.4 * H)], 24, MAT("brass_bright"), loc=(0, 0.88 * R, 0)))
    o = join(parts, "knob_" + c.get("label", ""))
    for m_ in o.modifiers: pass
    P.bevel(o, 0.03 * R, 2, 35)
    at(o, c["x"], c["y"], 0.0, ang(-135 + 270 * c.get("v", 0.5)))
    # washer under big knobs
    if c["r"] >= 60 and kind != "seal":
        at(P.bevel(P.lathe("washer", [(0.9 * R, 0.5), (1.12 * R, 0.45), (1.16 * R, 0.25), (1.16 * R, 0), (0.9 * R, 0)], 128, MAT("brass_dark")), 0.05), c["x"], c["y"])
    return o

def grid(name, x0, x1, y0, y1, Z, keep, material):
    ny, nx = Z.shape
    X, Y = np.meshgrid(np.linspace(x0, x1, nx), np.linspace(y1, y0, ny))
    V = np.stack([X, Y, Z], -1).reshape(-1, 3)
    idx = np.arange(nx * ny).reshape(ny, nx)
    q = np.stack([idx[:-1, :-1], idx[1:, :-1], idx[1:, 1:], idx[:-1, 1:]], -1).reshape(-1, 4)
    q = q[keep.reshape(-1)[q].all(1)]
    uv = np.stack([(X - x0) / (x1 - x0), (Y - y0) / (y1 - y0)], -1).reshape(-1, 2)
    return P.mesh_obj(name, V, q, material, True, uv)

def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        for m in list(o.modifiers):
            bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier=m.name)
        if o.type != "MESH":
            bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.convert(target="MESH"); o.select_set(False)
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]; bpy.ops.object.join()
    o = bpy.context.object; o.name = name; bpy.ops.object.select_all(action="DESELECT"); return o

def chicken(c):
    """A stepped rotary switch: a pointed bar on a round boss."""
    R = L(c["r"]); body = {"chicken_bone": "bone", "chicken_iron": "blackiron", "chicken_brass": "brass", "chicken_copper": "copper"}[c["style"]]
    boss = P.lathe("boss", [(0, 1.8), (0.62 * R, 1.75), (0.7 * R, 1.5), (0.74 * R, 0.0), (0.7 * R, 0)], 180, MAT("black" if body != "blackiron" else "brass_dark"), mod=knurl(40, 0.02 * R, 0.3))
    w = 0.40 * R; out = []
    for t in np.linspace(0, 1, 9): out.append((w * 0.5 * math.cos(math.pi * t) * (1 - 0.2 * t), -0.92 * R - 0.12 * R * math.sin(math.pi * t)))
    pts = [(w * 0.5, -0.9 * R), (w * 0.36, 0.95 * R), (0.0, 1.22 * R), (-w * 0.36, 0.95 * R), (-w * 0.5, -0.9 * R)] + out[::-1][1:-1]
    bar = P.curve_outline("bar", [pts], 0.75 * R, MAT(body), bev=0.12 * R, z=0.9)
    o = join([boss, bar], "step")
    dot = P.lathe("dot", [(0, 0.75 * R + 0.95 + 0.1 * R), (0.08 * R, 0.75 * R + 0.9 + 0.1 * R), (0.09 * R, 0.75 * R)], 32, MAT("bone" if body != "bone" else "black"), loc=(0, 0.8 * R, 0))
    o = join([o, dot], "step_" + c.get("label", ""))
    n = len(c["pos"]); sp = c.get("span", 120)
    a = -sp / 2 + sp * c.get("v", 0) / max(n - 1, 1) + c.get("rot", 0)
    return at(o, c["x"], c["y"], 0, ang(a))

def slider(c, vertical=True):
    cw, ch = L(c["cw"]), L(c["ch"]); st = c["style"]
    if vertical: x, y = c["x"], c["y0"] + (1 - c.get("v", 0.5)) * (c["y1"] - c["y0"])
    else: x, y = c["x0"] + c.get("v", 0.5) * (c["x1"] - c["x0"]), c["y"]
    parts = []
    stem = P.box("stem", L(8), L(8), 2.4, (0, 0, -1.0), MAT("black"), 0.05); parts.append(stem)
    if st == "bone_tablet":
        w, h = cw, ch; pts = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2 - w / 2)] + [(w / 2 * math.cos(t), h / 2 - w / 2 + w / 2 * math.sin(t)) for t in np.linspace(0, math.pi, 17)[1:-1]] + [(-w / 2, h / 2 - w / 2)]
        tab = P.curve_outline("tab", [pts], 2.2, MAT("bone"), bev=0.35, z=0.3); parts.append(tab)
        parts.append(P.box("groove", w * 0.78, L(3.5), 0.4, (0, 0, 0.3 + 2.2 + 0.25), MAT("black"), 0.05))
        parts.append(P.box("g2", L(3), h * 0.35, 0.3, (0, h * 0.12, 0.3 + 2.2 + 0.2), MAT("black"), 0.04))
    elif st == "iron_fader":
        parts.append(P.box("cap", cw, ch, 2.8, (0, 0, 0.3 + 1.4), MAT("iron"), 0.35))
        for k in range(-3, 4):
            if k: parts.append(P.box("rib", cw * 0.86, L(4), 0.5, (0, k * ch * 0.12, 0.3 + 2.8 + 0.1), MAT("iron"), 0.12))
        parts.append(P.box("line", cw * 0.9, L(3), 0.6, (0, 0, 0.3 + 2.8 + 0.12), MAT("bone"), 0.1))
    elif st == "brass_guide":
        parts.append(P.box("cap", ch, cw, 2.4, (0, 0, 0.3 + 1.2), MAT("brass"), 0.3))
        for k in range(-3, 4): parts.append(P.box("rib", L(3.5), cw * 0.8, 0.45, (k * ch * 0.11, 0, 0.3 + 2.4 + 0.08), MAT("brass_dark"), 0.12))
        parts.append(P.box("line", L(3), cw * 0.9, 0.6, (0, 0, 0.3 + 2.4 + 0.15), MAT("black"), 0.1))
    o = join(parts, "slider_" + c.get("label", ""))
    for m in o.modifiers: pass
    return at(o, x, y)

def toggle(c):
    # 0.14: the Bakelite ball (Kristoff's pick of four): a big black ball on a short steel stem, a brass collar and a brass
    # nut a third wider. The stem is short so the ball stays clear of the IN / OUT labels in both positions.
    R = L(c.get("tr", 20)); B = 1.3 * R; Bn = 1.35 * B
    nut = P.lathe("nut", [(0, 0), (Bn * 0.4, 1.0), (Bn * 0.95, 1.0), (Bn, 0.8), (Bn, 0.1), (Bn * 0.95, 0)], 6, MAT("brass"))
    nut.rotation_euler[2] = math.radians(30)
    bush = P.lathe("bush", [(0.42 * B, 2.6), (0.5 * B, 2.5), (0.5 * B, 0.9)], 48, MAT("steel"), mod=lambda th, r, z: 0.03 * B * np.sin(z * 18))
    up = c.get("v", 1) == 1
    stem = P.lathe("stem", [(0, 1.5), (0.17 * B, 1.5), (0.17 * B, 0.9), (0.26 * B, 0.6)], 48, MAT("steel"))
    collar = P.lathe("collar", [(0, 0.35 * B), (0.24 * B, 0.3 * B), (0.26 * B, 0.0), (0, 0.0)], 48, MAT("brass_bright")); collar.location = (0, 0, 1.15)
    ball = P.lathe("ball", [(0.45 * B * math.sin(t), 0.45 * B * (1 - math.cos(t))) for t in np.linspace(math.pi, 0.0, 25)], 64, MAT("bakelite"))
    ball.location = (0, 0, 1.35)
    bat = join([stem, collar, ball], "bat")
    bat.location = (0, 0, 2.3); bat.rotation_euler[0] = -0.55 if up else 0.55
    o = join([nut, bush, bat], "toggle"); P.bevel(o, 0.04, 2)
    f = c.get("ts", 1.0); o.scale = (f, f, 0.5)   # half as tall: seen from above it looks the same, and the shadow stays short
    return at(o, c["x"], c["y"])

def button(c):
    R = L(c["r"]); st = c["style"]
    ring = {"bone_key": "brass_dark", "pewter_key": "pewter", "iron_key": "blackiron"}[st]
    cap = {"bone_key": "bone", "pewter_key": "bone", "iron_key": "iron"}[st]
    bez = P.lathe("bez", [(0.78 * R, 1.2), (0.85 * R, 1.6), (0.97 * R, 1.5), (R, 1.0), (R, 0.03), (0.97 * R, 0), (0.78 * R, 0)], 128, MAT(ring))
    capo = P.lathe("cap", [(0, 2.6), (0.4 * R, 2.55), (0.62 * R, 2.35), (0.72 * R, 1.9), (0.74 * R, 0.3)], 128, MAT(cap))
    parts = [bez, capo]
    lit = lit_of(c)
    if c.get("lamp"):
        parts.append(P.lathe("jewel", [(0, 2.95), (0.16 * R, 2.85), (0.26 * R, 2.5), (0.27 * R, 2.2)], 10, emissive("btn", c["lamp"], 6 * lit, (0.15, 0.08, 0.03))))
    else:
        parts.append(P.lathe("jewel", [(0, 2.9), (0.14 * R, 2.82), (0.22 * R, 2.55), (0.23 * R, 2.3)], 10, emissive("btn", (1.0, 0.45, 0.1), 5 * lit, (0.10, 0.05, 0.02))))
    o = join(parts, "btn_" + c.get("label", "")); P.bevel(o, 0.04, 2)
    return at(o, c["x"], c["y"], -0.25 if lit else 0.0)

def lamp(c):
    R = L(c["r"]); col = c["col"]; lit = lit_of(c)
    bez = P.lathe("bez", [(0.70 * R, 0.8), (0.80 * R, 1.25), (R, 1.0), (1.08 * R, 0.4), (1.08 * R, 0), (0.7 * R, 0)], 96, MAT("brass_dark" if c.get("style") != "ember" else "blackiron"))
    n = 10 if c.get("style") == "jewel" else 64
    lens = P.lathe("lens", [(0, 1.9 + 0.2 * R), (0.35 * R, 1.8 + 0.18 * R), (0.62 * R, 1.3), (0.72 * R, 0.6)], n, emissive("lamp", col, 6 * lit ** 1.5, tuple(0.05 * v + 0.006 for v in col)))
    o = join([bez, lens], "lamp"); P.bevel(o, 0.03, 2)
    return at(o, c["x"], c["y"])

def screws():
    for x, y in [(60, 60), (M.PW - 60, 60), (60, M.PH - 60), (M.PW - 60, M.PH - 60)]:
        R = L(15)
        h = P.lathe("screw", [(0, 1.1), (0.5 * R, 1.0), (0.85 * R, 0.7), (R, 0.3), (R, 0), (0.9 * R, -0.1)], 96, MAT("brass"))
        slot = P.box("slot", 2.4 * R, 0.22 * R, 1.0, (0, 0, 1.0), None, 0.0)
        b = h.modifiers.new("slot", "BOOLEAN"); b.object = slot; b.operation = "DIFFERENCE"
        bpy.context.view_layer.objects.active = h; bpy.ops.object.modifier_apply(modifier="slot"); bpy.data.objects.remove(slot)
        P.bevel(h, 0.04, 2); at(h, x, y, 0, np.random.RandomState(x + y).uniform(0, math.pi))

# ---------------- hero pieces ----------------
def face_texture(c, n=1024):
    """The Penitent's Scale's dial: aged bone paper, a GR scale round the pivot, a red Guilt zone."""
    cx, cy, Rf = c["x"], c["y"], c["face"]; px0, py0 = c["pivot"]
    k = n / (2 * Rf); rng = S.Rng(11)
    tp = lambda x, y: ((x - cx + Rf) * k, (y - cy + Rf) * k)
    base = np.array([0.62, 0.53, 0.37])
    v = S.fbm(rng, (n, n), (6, 20, 60, 150))
    yy, xx = np.mgrid[0:n, 0:n]; rr = np.hypot(xx - n / 2, yy - n / 2) / (n / 2)
    img = base * (1 + 0.15 * v)[..., None] * (1 - 0.45 * np.clip(rr - 0.55, 0, 1)[..., None] ** 1.2)
    ink = Image.new("L", (n, n), 0); d = ImageDraw.Draw(ink); red = Image.new("L", (n, n), 0); dr = ImageDraw.Draw(red)
    pxp, pyp = tp(px0, py0); Rs = 186 * k
    def P2(R_, a): t = math.radians(a); return (pxp + R_ * math.sin(t), pyp - R_ * math.cos(t))
    marks = [(0, "0"), (1, "1"), (2, "2"), (3, "3"), (5, "5"), (7, "7"), (10, "10"), (15, "15"), (20, "20")]
    A = lambda db: -42 + 84 * math.log1p(db) / math.log1p(20)
    d.arc([pxp - Rs, pyp - Rs, pxp + Rs, pyp + Rs], -90 - 42, -90 + 42, fill=255, width=int(2.2 * k))
    dr.arc([pxp - Rs - 8 * k, pyp - Rs - 8 * k, pxp + Rs + 8 * k, pyp + Rs + 8 * k], -90 + A(10), -90 + 42, fill=255, width=int(9 * k))
    for db in np.arange(0, 20.5, 0.5):
        if db > 10 and db % 1: continue
        big = any(db == m for m, _ in marks); l = (18 if big else 9) * k
        d.line([P2(Rs, A(db)), P2(Rs + l, A(db))], fill=255, width=int((2.6 if big else 1.4) * k))
    f = S.font("SpectralMedium.ttf", 21 * k); f2 = S.font("IMFellEnglishSC.ttf", 26 * k); f3 = S.font("SpectralMedium.ttf", 13 * k)
    for db, t in marks:
        d.text(P2(Rs + 30 * k, A(db)), t, font=f, fill=255, anchor="mm")
    d.text(tp(cx, cy + 50), "GUILT", font=f2, fill=255, anchor="mm")
    d.text(tp(cx, cy + 78), "dB  REDUCTION", font=f3, fill=255, anchor="mm")
    d.text(tp(cx, cy + 168), "ORDO PONDERIS", font=f3, fill=255, anchor="mm")
    I = S.blur(np.asarray(ink, np.float32) / 255, 0.6); Rr = S.blur(np.asarray(red, np.float32) / 255, 0.6)
    img = img * (1 - 0.9 * I[..., None]) + np.array([0.02, 0.015, 0.01]) * 0.9 * I[..., None]
    img = img * (1 - 0.85 * Rr[..., None]) + np.array([0.30, 0.02, 0.012]) * 0.85 * Rr[..., None]
    img = img * (1 - 0.25 * np.clip(S.fbm(rng, (n, n), (30, 90, 200, 400)) + 0.1, 0, 1))[..., None]   # foxing
    return np.dstack([np.clip(img, 0, 1), np.ones((n, n))])

def vu(c):
    R, Rf = L(c["r"]), L(c["face"])
    bez = P.lathe("bezel", [(Rf - 0.3, -1.25), (Rf, 0.4), (Rf + 0.15 * (R - Rf), 1.5), (Rf + 0.6 * (R - Rf), 1.9), (R * 0.97, 1.4), (R, 0.7), (R * 1.01, 0)], 360, MAT("brass"),
                  mod=knurl(160, 0.012 * R, 0.0) if False else None)
    P.bevel(bez, 0.06); at(bez, c["x"], c["y"])
    for i in range(8):   # bezel screws
        a = 22.5 + 45 * i; x, y = pt(c["x"], c["y"], (c["face"] + c["r"]) / 2 + 6, a)
        s = P.lathe("bs", [(0, 2.25), (L(5), 2.1), (L(7), 1.6)], 32, MAT("brass_dark")); at(s, x, y)
    face = P.mesh_obj("face", [], np.zeros((0, 4), int))
    bpy.data.objects.remove(face)
    bpy.ops.mesh.primitive_circle_add(vertices=256, radius=Rf + 0.2, fill_type="NGON"); fo = bpy.context.object; fo.name = "face"
    me = fo.data; ul = me.uv_layers.new(name="UVMap")
    for lp in me.loops:
        co = me.vertices[lp.vertex_index].co; ul.data[lp.index].uv = (co.x / (2 * Rf) + 0.5, co.y / (2 * Rf) + 0.5)
    fo.data.materials.append(P.image_mat("dial", face_texture(c), rough=0.7, emit=0.9))
    at(fo, c["x"], c["y"], -1.15)
    # needle: black with a red tip, on a domed pivot cap
    v = c.get("v", 0.4); a = -42 + 84 * v
    nl = L(c["nl"]); n1 = P.box("needle", L(2.6), nl * 0.8, 0.12, (0, nl * 0.4, 0), MAT("black"), 0.02)
    n2 = P.box("tip", L(2.0), nl * 0.2, 0.12, (0, nl * 0.9, 0), emissive("ntip", (0.6, 0.02, 0.01), 0.0, (0.35, 0.02, 0.01), False), 0.02)
    nd = join([n1, n2], "needle"); at(nd, *c["pivot"], -0.55, ang(a))
    cap = P.lathe("pcap", [(0, -0.1), (L(12), -0.2), (L(16), -0.8), (L(16), -1.15)], 64, MAT("black")); at(cap, *c["pivot"])
    glass = P.lathe("glass", [(0, 0.9), (0.6 * Rf, 0.75), (Rf + 0.2, 0.35), (Rf + 0.2, 0.2)], 256, P.glass_mat("vuglass", rough=0.03))
    at(glass, c["x"], c["y"])

def candles(c):
    for x, yt, lit in zip(c["xs"], c["ytop"], c["lit"] if LIT is None else [LIT] * len(c["xs"])):
        r = L(c["w"] / 2); h = L(c["ybase"] - yt)
        rng = np.random.RandomState(int(x))
        ph = rng.uniform(0, 6, 3)
        prof = [(0, h + 0.05)] + [(r * (0.55 + 0.45 * t), h - 0.12 * r * t ** 3) for t in np.linspace(0, 1, 6)[1:]] + [(r, 0.0)]
        cyl = P.lathe("candle", prof, 96, MAT("wax_candle"), mod=lambda th, rr, z: 0.06 * r * np.sin(3 * th + ph[0] + z * 1.7) * (rr > 0.6 * r))
        cyl.rotation_euler[0] = -math.pi / 2       # lie it along +y
        cyl.location = (*mm(x, c["ybase"]), -1.15); 
        # drips
        for k in range(2):
            dy = rng.uniform(0.0, 0.5) * h; dx = rng.choice([-1, 1]) * r * 0.75
            d = P.lathe("drip", [(0, 0.6), (r * 0.18, 0.5), (r * 0.2, 0.0)], 24, MAT("wax_candle"))
            d.scale = (1, 2.4, 1); cx, cy = mm(x, yt); d.location = (cx + dx * 0.5, cy - dy, -1.15 + r * 0.6)
        P.bevel(cyl, 0.03)
        wx, wy = mm(x, yt)
        wick = P.box("wick", L(2.2), L(10), L(2.2), (wx, wy + L(4), -1.15 + r * 0.4), MAT("black"), 0.02)
        dish = P.lathe("dish", [(0, 0.1), (1.35 * r, 0.1), (1.5 * r, 0.6), (1.55 * r, 0.5), (1.4 * r, 0)], 64, MAT("brass_dark"))
        dish.scale = (1, 0.35, 1); dish.location = (*mm(x, c["ybase"] + 3), -1.3)
        if lit > 0:
            fl = L(34 + 10 * lit)
            prof = [(0, fl), (0.10 * r, fl * 0.85), (0.32 * r, fl * 0.55), (0.42 * r, fl * 0.30), (0.34 * r, fl * 0.1), (0.0, 0.0)]
            f = P.lathe("flame", prof, 48, emissive("flame", (1.0, 0.50, 0.14), 18 * lit, (0.6, 0.3, 0.1), False))
            f.rotation_euler[0] = -math.pi / 2; f.location = (wx, wy + L(10), -1.15 + r * 0.4)
            core = P.lathe("core", [(0, fl * 0.35), (0.12 * r, fl * 0.25), (0.14 * r, fl * 0.1), (0, 0)], 24, emissive("core", (0.4, 0.55, 1.0), 6 * lit, (0.1, 0.1, 0.2), False))
            core.rotation_euler[0] = -math.pi / 2; core.location = (wx, wy + L(9), -1.15 + r * 0.45)
            pl = bpy.data.lights.new("cl", "POINT"); pl.energy = 900 * lit; pl.color = (1.0, 0.55, 0.2); pl.shadow_soft_size = 0.6
            po = bpy.data.objects.new("cl", pl); po.location = (wx, wy + fl * 0.4 + L(10), 1.2); bpy.context.scene.collection.objects.link(po)

def arch_pts(x0, x1, ys, r, ybot, n=40, inner=0):
    c1 = x0 + r; xm = (x0 + x1) / 2; rr = r - inner
    phi_apex = math.acos((xm - c1) / rr)
    left = [(c1 + rr * math.cos(f), ys - rr * math.sin(f)) for f in np.linspace(math.pi, phi_apex, n)]
    right = [(x0 + x1 - x, y) for x, y in left[::-1]][1:]
    return [(x0 + inner, ybot - inner)] + left + right + [(x1 - inner, ybot - inner)]

def reliquary(c):
    x0, x1, ys, r, yb = c["x0"], c["x1"], c["ys"], c["r"], c["ybot"]
    # the fixed parts below (tympanum, guides, tape, head, banner) were drawn for x0, x1 = 80, 520 and ys = 420: they follow the
    # reliquary's centre and width, and its height by c["sy"] (default: the width's scale)
    cx_, s_ = (x0 + x1) / 2, (x1 - x0) / 440; sy_ = c.get("sy", s_)
    T = lambda px, py: (cx_ + (px - 300) * s_, ys + (py - 420) * sy_)
    outer = [mm(*p) for p in arch_pts(x0, x1, ys, r, yb)]
    win = [mm(*p) for p in [(c["wx0"], ys), (c["wx1"], ys), (c["wx1"], c["wbot"]), (c["wx0"], c["wbot"])]]
    fr = P.curve_outline("frame", [outer, win], 3.0, MAT("brass"), bev=0.35)
    # inner bead and outer bead
    bead = P.curve_outline("bead", [[mm(*p) for p in arch_pts(x0 + 10, x1 - 10, ys, r - 10, yb - 10)], [mm(*p) for p in [(c["wx0"] - 8, ys - 8), (c["wx1"] + 8, ys - 8), (c["wx1"] + 8, c["wbot"] + 8), (c["wx0"] - 8, c["wbot"] + 8)]]], 0.5, MAT("brass_dark"), bev=0.2, z=3.0)
    # tympanum relief: the ouroboros raised on the pointed head
    k, sx, sy, sz = c["tymp"]; n = int(320 * s_); (X0, Y0), (X1, Y1) = T(150, 190), T(450, 410)
    m, _ = G.sigil_mask(k, n, int(n * (Y1 - Y0) / (X1 - X0)), (sx - X0) / (X1 - X0) * n, (sy - Y0) / (X1 - X0) * n, sz * n / (X1 - X0), S.Rng(3))
    m = S.blur(np.clip(m, 0, 1), 0.7)
    ny = m.shape[0]; yy, xx = np.mgrid[0:ny, 0:n]
    ax, ay = X0 + xx * (X1 - X0) / (n - 1), Y0 + yy * (Y1 - Y0) / (ny - 1)
    ins = np.zeros_like(m, bool)
    c1, c2 = x0 + 34 + (r - 34) - 0, x1 - r
    rr = r - 44; ins = (ay < ys - 12) & (np.hypot(ax - (x0 + r), ay - ys) < rr) & (np.hypot(ax - (x1 - r), ay - ys) < rr)
    (gx0, gy0), (gx1, gy1) = mm(X0, Y1), mm(X1, Y0)
    g = grid("tymp", gx0, gx1, gy0, gy1, 3.53 + 0.28 * m, ins, MAT("brass_bright")); g.location.z = 0
    # finial and jewel
    jx, jy, jr = c["jewel"]
    lamp(dict(x=jx, y=jy, r=jr, col=(1.0, 0.12, 0.04), lit=0.7, style="jewel"))
    # velvet backing, reels, head, tape, glass
    (vx0, vy0), (vx1, vy1) = mm(c["wx0"], c["wbot"]), mm(c["wx1"], ys)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((vx0 + vx1) / 2, (vy0 + vy1) / 2, -2.95)); pl = bpy.context.object
    pl.scale = (vx1 - vx0, vy1 - vy0, 1); pl.data.materials.append(MAT("velvet"))
    for i, (rx, ry, rp) in enumerate(c["reels"]):
        R = L(rp)
        pack = P.lathe("pack", [(0, -1.3), (0.78 * R, -1.3), (0.8 * R, -1.6), (0.8 * R, -2.4)], 128, MAT("tape"), mod=lambda th, rr, z: 0.004 * R * np.sin(th * 90)); at(pack, rx, ry)
        holes = []
        for j in range(3):
            a0 = math.radians(120 * j + 18); a1 = a0 + math.radians(84)
            ring = [(0.30 * R * math.sin(t), 0.30 * R * math.cos(t)) for t in np.linspace(a0 + 0.12, a1 - 0.12, 10)]
            ring += [(0.86 * R * math.sin(t), 0.86 * R * math.cos(t)) for t in np.linspace(a1, a0, 24)]
            holes.append(ring)
        rim = [(R * math.sin(t), R * math.cos(t)) for t in np.linspace(0, 2 * math.pi, 128, endpoint=False)]
        hub = [(0.10 * R * math.sin(t), 0.10 * R * math.cos(t)) for t in np.linspace(0, 2 * math.pi, 24, endpoint=False)]
        fl = P.curve_outline("flange", [rim] + holes + [hub], 0.28, MAT("steel"), bev=0.06, z=-1.25)
        hb = P.lathe("hub", [(0.1 * R, -0.5), (0.2 * R, -0.6), (0.24 * R, -0.95), (0.24 * R, -1.3)], 64, MAT("steel"))
        o = join([fl, hb], "reel"); at(o, rx, ry, 0, i * 0.9 + 0.3)
    hx, hy = c["head"]
    hd = P.box("head", L(64 * s_), L(30 * sy_), 1.8, (*mm(hx, hy), -2.0), MAT("steel"), 0.4)
    for gx in (240, 360):
        at(P.lathe("guide", [(0, 0.2), (L(9 * s_), 0.15), (L(10 * s_), -0.3), (L(10 * s_), -2.9)], 48, MAT("steel")), *T(gx, 790))
    cu = bpy.data.curves.new("tape", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = 0.05; cu.extrude = 0.55
    sp = cu.splines.new("POLY"); P_ = [T(*q) for q in [(146, 640), (231, 790), (260, 815), (340, 815), (369, 790), (454, 640)]]
    sp.points.add(len(P_) - 1)
    for p, q in zip(sp.points, P_): p.co = (*mm(*q), -1.8, 1)
    to = bpy.data.objects.new("tape", cu); P.link(to); cu.materials.append(MAT("tape"))
    bpy.ops.mesh.primitive_plane_add(size=1, location=((vx0 + vx1) / 2, (vy0 + vy1) / 2, 2.2)); gl = bpy.context.object
    gl.scale = (vx1 - vx0 + 1.5, vy1 - vy0 + 1.5, 1); gl.data.materials.append(P.glass_mat("pane", (0.92, 0.9, 0.82), 0.04))
    # banner with raised title
    b0, b1, t = c["banner"]
    pts = [(T(x_, 0)[0], y_) for x_, y_ in [(78, b0), (522, b0), (500, (b0 + b1) / 2), (522, b1), (78, b1), (100, (b0 + b1) / 2)]]
    ban = P.curve_outline("banner", [[mm(*p) for p in pts]], 1.4, MAT("blackiron"), bev=0.25)
    cu = bpy.data.curves.new("title", "FONT"); cu.body = t; cu.font = bpy.data.fonts.load(os.path.join(S.FONTS, "CinzelBold.ttf"))
    cu.size = L(58 * s_); cu.extrude = 0.18; cu.bevel_depth = 0.05; cu.align_x = "CENTER"; cu.align_y = "CENTER"; cu.space_character = 1.15
    to = bpy.data.objects.new("title", cu); P.link(to); to.location = (*mm(cx_, (b0 + b1) / 2), 1.62); cu.materials.append(MAT("brass_bright"))

def hood(c):
    r0, r1 = L(c["r0"]), L(c["r1"])
    A = np.linspace(c["a0"], c["a1"], 90)
    outer = [(r1 * math.sin(math.radians(a)), r1 * math.cos(math.radians(a))) for a in A]
    inner = [(r0 * math.sin(math.radians(a)), r0 * math.cos(math.radians(a))) for a in A[::-1]]
    h = P.curve_outline("hood", [outer + inner], c["h"], MAT("blackiron"), bev=0.5)
    cx, cy = mm(c["x"], c["y"]); h.location.x += cx; h.location.y += cy
    for a in np.linspace(c["a0"] + 8, c["a1"] - 8, 11):
        x, y = pt(c["x"], c["y"], (c["r0"] + c["r1"]) / 2, a)
        at(P.bevel(P.lathe("rivet", [(0, c["h"] + 0.55), (L(5), c["h"] + 0.45), (L(7.5), c["h"] + 0.05), (L(7.5), c["h"] - 0.3)], 32, MAT("iron")), 0.03), x, y)
    # straps that hold the hood down at both ends
    for a in (c["a0"] - 6, c["a1"] + 6):
        x, y = pt(c["x"], c["y"], (c["r0"] + c["r1"]) / 2, a)
        b = P.box("foot", L(62), L(26), 1.2, (0, 0, 0.6), MAT("iron"), 0.25); at(b, x, y, 0, ang(a + 90))

def barmeter(c):
    x0, x1, y0, y1 = c["x0"], c["x1"], c["y0"], c["y1"]
    o_ = [mm(*p) for p in [(x0 - 12, y0 - 12), (x1 + 12, y0 - 12), (x1 + 12, y1 + 12), (x0 - 12, y1 + 12)]]
    i_ = [mm(*p) for p in [(x0 + 2, y0 + 2), (x1 - 2, y0 + 2), (x1 - 2, y1 - 2), (x0 + 2, y1 - 2)]]
    P.curve_outline("frame", [o_, i_], 2.2, MAT("blackiron"), bev=0.35)
    for x, y in [(x0 - 2, y0 - 2), (x1 + 2, y0 - 2), (x0 - 2, y1 + 2), (x1 + 2, y1 + 2), (x0 - 2, (y0 + y1) / 2), (x1 + 2, (y0 + y1) / 2)]:
        at(P.lathe("rv", [(0, 2.75), (L(4), 2.65), (L(6), 2.2)], 24, MAT("iron")), x, y)
    (a0, b0), (a1, b1) = mm(x0, y1), mm(x1, y0)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, -1.55)); pl = bpy.context.object
    pl.scale = (a1 - a0, b1 - b0, 1); pl.data.materials.append(MAT("black"))
    sw, sh = c["seg"]; xc = (x0 + x1) / 2
    for i in range(c["n"]):
        y = c["y_first"] - i * c["pitch"]; lit = (i < c["lit"]) if LIT is None else bool(LIT)
        col = (1.0, 0.42, 0.06) if i < 14 else (1.0, 0.08, 0.03)
        s = 1.3 * (1 - 0.3 * i / 20) if lit else 0.0
        m = emissive("seg", col, s, tuple(0.035 * v + 0.006 for v in col))
        at(P.box("seg", L(sw), L(sh), 1.0, (0, 0, -1.0), m, 0.18), xc, y)

def chain(c):
    y = c["y"]; Lk = L(c["link"]); a, b = Lk * 0.30, Lk * 0.085
    x = c["x0"] + 22; i = 0
    while x < c["x1"] - 22:
        bpy.ops.mesh.primitive_torus_add(major_radius=a, minor_radius=b, major_segments=48, minor_segments=16)
        t = bpy.context.object; t.scale = (1.55, 1, 1); t.data.materials.append(MAT("iron"))
        cx, cy = mm(x, y)
        if i % 2 == 0: t.location = (cx, cy, b * 1.05)
        else: t.rotation_euler[0] = math.pi / 2; t.location = (cx, cy, a * 0.95)
        x += c["link"] * 0.62; i += 1
    for xe in (c["x0"] + 10, c["x1"] - 10):
        at(P.bevel(P.lathe("eye", [(0, 1.8), (L(8), 1.7), (L(12), 0.9), (L(12), 0)], 48, MAT("iron")), 0.04), xe, y)

def strap(c):
    y0, y1 = c["y0"], c["y1"]; (_, b0), (_, b1) = mm(0, y1), mm(0, y0)
    s = P.box("strap", M.PW / P.PX + 0.6, b1 - b0, 1.2, (0, (b0 + b1) / 2, 0.55), MAT("leather"), 0.3)
    for yy in (y0 + 9, y1 - 9):
        for x in np.arange(16, M.PW - 10, 15):
            if abs(x - c["buckle"]) < 46: continue
            at(P.box("st", L(8), L(2.4), 0.25, (0, 0, 1.18), MAT("thread"), 0.05), x, yy)
    bx = c["buckle"]; w, h = 64, (y1 - y0) + 34
    o_ = [mm(*p) for p in [(bx - w / 2, (y0 + y1) / 2 - h / 2), (bx + w / 2, (y0 + y1) / 2 - h / 2), (bx + w / 2, (y0 + y1) / 2 + h / 2), (bx - w / 2, (y0 + y1) / 2 + h / 2)]]
    i_ = [mm(*p) for p in [(bx - w / 2 + 12, (y0 + y1) / 2 - h / 2 + 12), (bx + w / 2 - 12, (y0 + y1) / 2 - h / 2 + 12), (bx + w / 2 - 12, (y0 + y1) / 2 + h / 2 - 12), (bx - w / 2 + 12, (y0 + y1) / 2 + h / 2 - 12)]]
    P.curve_outline("buckle", [o_, i_], 1.0, MAT("brass"), bev=0.3, z=0.9)
    pr = P.box("prong", L(70), L(7), 0.6, (0, 0, 2.2), MAT("brass_dark"), 0.12); at(pr, bx - 18, (y0 + y1) / 2)
    hole = P.lathe("hole", [(0, 1.21), (L(5), 1.21)], 16, MAT("black")); at(hole, bx + 75, (y0 + y1) / 2)

BUILD = dict(knob=knob, step=chicken, vslider=lambda c: slider(c, True), hslider=lambda c: slider(c, False), toggle=toggle, button=button, lamp=lamp,
             vu=vu, candles=candles, reliquary=reliquary, hood=hood, barmeter=barmeter, chain=chain, strap=strap)

def build(spec, seed=3):
    t = time.time()
    # the cache is keyed by the plate's width and the spec itself, so an edited spec never reuses old maps
    key = hashlib.sha1(repr((M.PW, seed, sorted((k, repr(v)) for k, v in spec.items()))).encode()).hexdigest()[:10]
    os.makedirs("/tmp/bl", exist_ok=True); cache = f"/tmp/bl/maps_{spec['name']}_{key}.npz"
    if os.environ.get("MAPCACHE") and os.path.exists(cache):
        z = np.load(cache); m = {k: z[k] for k in z.files}; m["coat"] = float(m["coat"])
    else:
        m = M.build(spec, seed); np.savez(cache, **{k: v for k, v in m.items() if k in ("height", "albedo", "rough", "metal", "normal", "inside", "coat")})
    print("maps", round(time.time() - t, 1)); t = time.time()
    pm = dict(albedo=P.image("pa", m["albedo"], False), rough=P.image("pr", m["rough"]), metal=P.image("pm", m["metal"]), normal=P.image("pn", m["normal"]))
    plate = P.mapped_material("plate", pm, coat=m["coat"], coat_rough=0.3)
    P.plate_mesh("plate", m["height"], m["inside"], plate)
    screws()
    global CTL_OBJS; CTL_OBJS = []
    for c in spec["controls"]:
        before = set(bpy.data.objects.keys()); BUILD[c["k"]](c)
        CTL_OBJS.append(sorted(set(bpy.data.objects.keys()) - before))
    print("scene", round(time.time() - t, 1))
    return m

def render(path, spp=128, scale=100):
    sc = bpy.context.scene; sc.cycles.samples = spp; sc.render.resolution_percentage = scale
    sc.render.image_settings.file_format = "PNG"; sc.render.image_settings.color_mode = "RGBA"
    sc.render.filepath = path; t = time.time(); bpy.ops.render.render(write_still=True); print("render", round(time.time() - t, 1), path)

if __name__ == "__main__":
    name = sys.argv[1]; spp = int(sys.argv[2]) if len(sys.argv) > 2 else 64; scale = int(sys.argv[3]) if len(sys.argv) > 3 else 25
    spec = [s for s in specs6.SIX if s["name"] == name][0]
    reset(); build(spec)
    if len(sys.argv) > 4: bpy.ops.wm.save_as_mainfile(filepath=sys.argv[4])
    render(f"/tmp/bl/{name.lower()}_{scale}.png", spp, scale)
