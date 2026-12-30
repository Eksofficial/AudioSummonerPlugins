"""Export one redesigned faceplate in the kit's format, and as Sanctum assets.

  python3.13 export.py NAME [strip-spp] [only]

out/NAME/faceplate_layers/: albedo, diffuse_light, ao, shadow, specular, soot, composite, emission, height, normal,
brass_mask, engrave_mask at 600 x 2100 (2x) and @1x, and manifest.json in the kit's format.
out/NAME/assets/: rendered frames for every moving part (knobs: 64 frames over 270 degrees, light fixed).
Sanctum: the same images scaled to the bay (Assets/NN_*.png, 2x) and out/NAME/sanctum.json, the rows for SanctumArt.h.
"""
import bpy, math, os, sys, json, time
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
os.environ.setdefault("MAPCACHE", "1")
import scene as SC, specs6, specs16, specs_wide, heroes, maps as M, bparts as P
heroes.register()
import OpenEXR

NAME = sys.argv[1]; FSPP = int(sys.argv[2]) if len(sys.argv) > 2 else 32
ONLY = sys.argv[3].split(",") if len(sys.argv) > 3 else None          # debug: only these control labels
SPEC = [s for s in (specs_wide.WIDE if M.PW != 600 else specs6.SIX + specs16.FIFTEEN) if s["name"] == NAME][0]
OUT = os.path.join(HERE, "out", NAME.lower()); LAY = os.path.join(OUT, "faceplate_layers"); KIT = os.path.join(OUT, "assets")
ASSETS = os.environ.get("ASSETS_DIR") or os.path.normpath(os.path.join(HERE, "..", "..", "Assets"))   # ASSETS_DIR: render somewhere else (a test) without touching the plugin
for d in (LAY, KIT): os.makedirs(d, exist_ok=True)
TAG = SPEC.get("tag") or dict(BINDING="bd", APSE="ap", LITANY="lt", SCROLL="sl", BRAND="bn", SEAL="se")[NAME]
MID = SPEC.get("mid") or dict(BINDING=4, APSE=7, LITANY=2, SCROLL=17, BRAND=5, SEAL=10)[NAME]
MOVING = {"knob", "step", "vslider", "hslider", "toggle", "button"}
S2 = 1000 / 2100; BAYW = 292 if M.PW == 600 else 438; PAD = (BAYW - M.PW * S2) / 2   # kit 2x px -> bay 2x px (a wide plate: a bay of 438 = 219 design px)
def bay(x, y): return ((x * S2 + PAD) / 2, y * S2 / 2)              # kit 2x px -> bay points
PIDS = dict(
    BINDING={"CHARACTER": "cp_char", "THRESHOLD": "cp_thr", "ATTACK": "cp_att", "RELEASE": "cp_rel", "TREMBLE": "cp_tremble",
             "RATIO": "cp_ratio", "MAKEUP": "cp_make", "AUTO": "cp_auto", "SC HP": "cp_schp", "IN": "cp_in"},
    APSE={"DECAY": "rv_decay", "ROOM": "rv_room", "SIZE": "rv_size", "PRE": "rv_pre", "MIX": "rv_mix", "DUCK": "rv_duck",
          "SEANCE": "rv_seance", "FREEZE": "rv_freeze", "IN": "rv_in"},
    LITANY={"HIGH": "eq_hg", "PRES.": "eq_pg", "BODY": "eq_bg", "LOW": "eq_lg", "SHAPE": "eq_shape", "SWING": "eq_swing", "IN": "eq_in",
            "F0": "eq_hf", "F1": "eq_pf", "F2": "eq_bf", "F3": "eq_lf"},
    SCROLL={"SPEED": "sc_speed", "DRIVE": "sc_drive", "HISS": "sc_hiss", "WOW": "sc_wow", "FLUTTER": "sc_flutter", "BUMP": "sc_bump",
            "AGE": "sc_age", "IN": "sc_in"},
    BRAND={"DRIVE": "br_drive", "TYPE": "br_type", "TONE": "br_tone", "MIX": "br_mix", "HUNGER": "br_hunger", "AUTO GAIN": "br_auto", "IN": "br_in"},
    SEAL={"GAIN": "se_gain", "CEILING": "se_ceil", "RELEASE": "se_rel", "WAX": "se_wax", "IN": "se_in"},
).get(NAME, {})
KNOBLIKE = {"br_tone"}          # continuous parameters on a detented switch: drawn as a knob with one frame per detent
# what each lamp reads: (source, k, lo, hi, curve)
LAMPSRC = dict(BINDING=[("mod", 0, 2 * i, 2 * i + 2, 0) for i in range(10)], LITANY=[("mod", 0, 0, 1, 0)],
               BRAND=[("mod", 0, 0, 0.3, 0), ("mod", 1, 0, 1, 0)]).get(NAME, [])
SEG_DB = [0, 0.75, 1.5, 2.25, 3, 3.75, 4.5, 5.25, 6, 7, 8, 9, 10, 11.4, 12.9, 14.3, 15.7, 17.1, 18.6, 20, 21.5]

# ---------- helpers ----------
lum = lambda a: a[..., :3] @ np.array([0.2126, 0.7152, 0.0722], np.float32)
def srgb(a): return np.clip(a, 0, 1) ** (1 / 2.2)
def u8(a): return (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)
def layer(name, a, to_srgb=False):
    a = np.asarray(a, np.float32)
    if to_srgb: a = np.concatenate([srgb(a[..., :3]), a[..., 3:]], -1)
    im = Image.fromarray(u8(a), {1: "L", 3: "RGB", 4: "RGBA"}[a.shape[-1]] if a.ndim == 3 else "L")
    im.save(os.path.join(LAY, name + ".png"), optimize=True)
    im.resize((im.width // 2, im.height // 2), Image.LANCZOS).save(os.path.join(LAY, name + "@1x.png"), optimize=True)
def half(a): return np.asarray(Image.fromarray(u8(a)).resize((M.PW, M.PH), Image.LANCZOS), np.float32) / 255

NAMES = dict(DiffCol="Diffuse Color", DiffDir="Diffuse Direct", DiffInd="Diffuse Indirect", GlossDir="Glossy Direct",
             GlossInd="Glossy Indirect", AO="Ambient Occlusion", Emit="Emission", Combined="Combined")
def exr(path):
    """Blender 5 writes one part per pass, rows top-down."""
    f = OpenEXR.File(path, separate_channels=True); out = {}
    for part in f.parts:
        for k, v in part.channels.items():
            nm, _, c = k.rpartition("."); out.setdefault(nm.split(".")[-1], {})[c] = np.asarray(v.pixels, np.float32)
    def get(n):
        d = out[NAMES.get(n, n)]
        return np.stack([d[c] for c in "RGBA" if c in d], -1)
    return get

def png_render(spp):
    sc = bpy.context.scene; sc.cycles.samples = spp; f = sc.render.image_settings
    f.media_type = "IMAGE"; f.file_format = "PNG"; f.color_mode = "RGBA"; f.color_depth = "16"
    p = os.path.join(OUT, "_r.png"); sc.render.filepath = p; bpy.ops.render.render(write_still=True)
    a = np.asarray(Image.open(p), np.float32); os.remove(p)
    return a / (65535.0 if a.max() > 255.5 else 255.0)

def show(names):
    keep = set(names)
    for o in bpy.data.objects:
        if o.type in ("CAMERA", "EMPTY") or o.name == "key": continue
        o.hide_render = o.name not in keep

def border(box):
    r = bpy.context.scene.render; x0, y0, x1, y1 = box
    r.use_border = True; r.use_crop_to_border = True
    r.border_min_x, r.border_max_x = x0 / M.PW, x1 / M.PW
    r.border_min_y, r.border_max_y = 1 - y1 / M.PH, 1 - y0 / M.PH
def no_border(): bpy.context.scene.render.use_border = False

def square(x, y, h):
    h = int(math.ceil(h)); x0, y0 = int(round(x)) - h, int(round(y)) - h
    return (x0, y0, x0 + 2 * h, y0 + 2 * h)

def to_bay(a, frames=1):
    """Scale a kit 2x strip (frames stacked vertically) to the bay's 2x, frame by frame."""
    a = u8(a); fh = a.shape[0] // frames; W = a.shape[1]
    fw2, fh2 = max(2, int(round(W * S2))), max(2, int(round(fh * S2)))
    out = Image.new("RGBA", (fw2, fh2 * frames))
    for i in range(frames): out.paste(Image.fromarray(a[i * fh:(i + 1) * fh], "RGBA").resize((fw2, fh2), Image.LANCZOS), (0, i * fh2))
    return out

ROWS, MAN_CTL, MAN_LED, ASSET_NAMES = [], [], [], []
def asset(name, img):
    fn = f"{TAG}_{name}.png"; img.save(os.path.join(ASSETS, fn), optimize=True); ASSET_NAMES.append(fn)
    return fn.replace(".", "_").replace("-", "_")
def kit_strip(name, a): Image.fromarray(u8(a), "RGBA").save(os.path.join(KIT, name), optimize=True)
def man(cid, typ, label, x, y, r):
    d = dict(id=cid, type=typ)
    if label: d["label"] = label
    d.update(x2x=round(float(x), 1), y2x=round(float(y), 1), r2x=round(float(r), 1), x1x=round(x / 2, 1), y1x=round(y / 2, 1), r1x=round(r / 2, 1))
    MAN_CTL.append(d)
def F(v): return f"{float(v):.2f}f"
def row(kind, param=None, x=0, y=0, img=None, frame=0, r=0, choices=(), src="none", k=0, lo=0, hi=1, curve=0, a0=0, a1=0, pivot=0,
        dx=0, dy=0, n=1, rows=1, invert=False, each=False, lit=None, flicker=False):
    q = lambda s: f'"{s}"' if s else "nullptr"
    ROWS.append(f'{{ {kind}, {q(param)}, {F(x)}, {F(y)}, {q(img)}, {int(frame)}, {F(r)}, {{{", ".join(str(int(c)) for c in choices)}}}, '
                f'{src}, {k}, {F(lo)}, {F(hi)}, {curve}, {F(a0)}, {F(a1)}, {F(pivot)}, {F(dx)}, {F(dy)}, {n}, {rows}, '
                f'{str(invert).lower()}, {str(each).lower()}, {q(lit)}, {str(flicker).lower()} }}')
def slug(s): return s.lower().replace(" ", "_").replace(".", "").replace("-", "_")   # resource names: letters, digits and _ only

def label_of(c, i):
    if c.get("id"): return c["id"]
    if c["k"] == "knob" and not c.get("label"):
        free = [q for q in SPEC["controls"] if q["k"] == "knob" and not q.get("label")]
        return f"F{[j for j, q in enumerate(free) if q is c][0]}"
    if c["k"] == "toggle": return "IN"
    return c.get("label") or f"c{i}"

def build(lit):
    SC.LIT = lit; sc = SC.reset(); SC.build(SPEC)
    sc.cycles.seed = 7; sc.render.use_persistent_data = True
    plate_objs, moving, needle = [], [], []
    owner = {}
    for c, objs in zip(SPEC["controls"], SC.CTL_OBJS):
        for n in objs: owner[n] = c
    for o in bpy.data.objects:
        if o.type in ("CAMERA", "EMPTY") or o.name == "key": continue
        c = owner.get(o.name)
        if c is not None and c["k"] in MOVING and not o.name.startswith("washer"): moving.append(o.name)
        elif o.name.startswith("needle"): needle.append(o.name)
        else: plate_objs.append(o.name)
    return sc, plate_objs, moving, needle

# ================= 1. the plate, every lamp dark, nothing that moves =================
T0 = time.time()
sc, PLATE_OBJS, MOVING_OBJS, NEEDLE = build(0)
vl = sc.view_layers[0]
for p in ("use_pass_diffuse_color", "use_pass_diffuse_direct", "use_pass_diffuse_indirect", "use_pass_glossy_direct",
          "use_pass_glossy_indirect", "use_pass_ambient_occlusion", "use_pass_emit"):
    setattr(vl, p, True)
sc.world.light_settings.distance = 4.0
if not ONLY:
    show(PLATE_OBJS); no_border()
    sc.render.use_compositing = False
    f = sc.render.image_settings; f.media_type = "MULTI_LAYER_IMAGE"; f.file_format = "OPEN_EXR_MULTILAYER"; f.color_depth = "32"
    ex = os.path.join(OUT, "_passes.exr"); sc.render.filepath = ex; sc.cycles.samples = 128
    bpy.ops.render.render(write_still=True); G = exr(ex)
    dcol, ddir, dind, gdir, gind, aop = (G(n) for n in ("DiffCol", "DiffDir", "DiffInd", "GlossDir", "GlossInd", "AO"))
    alpha = G("Combined")[..., 3:4]; emit = G("Emit")[..., :3]
    key = bpy.data.objects["key"].data; key.use_shadow = False; sc.cycles.samples = 32
    bpy.ops.render.render(write_still=True); ddir_ns = exr(ex)("DiffDir"); key.use_shadow = True
    os.remove(ex)
    COMP = png_render(128)
    np.save(os.path.join(OUT, "_comp.npy"), COMP)
    sh = np.clip(1 - lum(ddir) / np.maximum(lum(ddir_ns), 1e-5), 0, 1) * (lum(ddir_ns) > 1e-4)
    light = (ddir + dind)[..., :3]; spec = (gdir + gind)[..., :3]
    z = np.zeros_like(alpha)
    # a self-lit face (the meter's dial) has no diffuse colour: it goes into albedo with full light, so the layers still add up
    selflit = (lum(emit) > 0.01)[..., None]
    layer("albedo", np.concatenate([np.where(selflit, emit, dcol[..., :3]), alpha], -1), True)
    dl = light / max(float(np.percentile(light, 99.7)), 1e-5)
    layer("diffuse_light", np.concatenate([np.where(selflit, 1.0, dl), alpha], -1), True)
    layer("ao", np.concatenate([z, z, z, np.clip(1 - aop[..., :1], 0, 1) * alpha * 0.85], -1))
    layer("shadow", np.concatenate([z, z, z, sh[..., None] * alpha * 0.9], -1))
    layer("specular", np.concatenate([spec, alpha], -1), True)
    mp = M.build(SPEC, 3)
    layer("soot", np.concatenate([z, z, z, half(mp["soot"])[..., None] * alpha * 0.6], -1))
    h = mp["height"]; layer("height", half((h - h.min()) / max(np.ptp(h), 1e-6)))
    layer("normal", half(mp["normal"][..., :3] * 0.5 + 0.5 if mp["normal"].min() < 0 else mp["normal"][..., :3]))
    layer("brass_mask", half(np.clip(mp["inlay"], 0, 1)))
    layer("engrave_mask", half(np.clip(mp["engrave"], 0, 1)))
    layer("composite", COMP)
    pl = Image.fromarray(u8(COMP), "RGBA").resize((int(round(M.PW * S2)), 1000), Image.LANCZOS)
    bg = Image.new("RGB", (BAYW, 1000), (3, 3, 3)); bg.paste(pl, (int(round(PAD)), 0), pl)
    pfn = f"{TAG}_plate.jpg"; bg.save(os.path.join(ASSETS, pfn), quality=92, optimize=True)
    print("plate layers", round(time.time() - T0), "s", flush=True)
    if os.environ.get("LAYERS_ONLY"): sys.exit(0)
else:
    cp = os.path.join(OUT, "_comp.npy")
    if os.path.exists(cp): COMP = np.load(cp)
    else: show(PLATE_OBJS); no_border(); COMP = png_render(16)
PLATE = f"{TAG}_plate_jpg"; ASSET_NAMES.append(f"{TAG}_plate.jpg")

# ================= 2. the frames of everything that moves =================
plate = bpy.data.objects["plate"]
def frames(objs, box, n, pose, catch=True, spp=None):
    show(objs + (["plate"] if catch else PLATE_OBJS)); plate.is_shadow_catcher = catch; border(box)
    out = []
    for i in range(n): pose(i); out.append(png_render(spp or FSPP))
    plate.is_shadow_catcher = False; no_border()
    if catch: out = [keep_cast(a, box) for a in out]
    return np.concatenate(out, 0)

def keep_cast(a, box):
    """Keep only the shadow the key light casts (down and right of the part, from the top-left key), not the faint
    self-shadowing of the engraved plate or the HDRI's thin fill shadows that the shadow catcher also picks up."""
    a = a.copy(); A = a[..., 3]
    obj = (A > 0.97) & (lum(a) > 0.008)
    cx, cy = P.mm((box[0] + box[2]) / 2, (box[1] + box[3]) / 2)
    th = math.atan2(330 - cy, 230 + cx)              # image: right and down, away from the key
    reach = np.zeros_like(obj); H, W = obj.shape
    for dth in (-0.2, -0.1, 0.0, 0.1, 0.2):
        dx, dy = math.cos(th + dth), math.sin(th + dth)
        for t in range(0, 160, 2):
            ox, oy = int(round(dx * t)), int(round(dy * t))
            if ox >= W or oy >= H: break
            reach[oy:, ox:] |= obj[:H - oy, :W - ox]
    from PIL import ImageFilter
    r = Image.fromarray((reach * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(7)).filter(ImageFilter.GaussianBlur(2))
    reach = np.asarray(r, np.float32) / 255
    shadow = ~obj
    A2 = np.where(shadow, np.clip((A - 0.05) / 0.95, 0, 1) * np.clip(reach * 1.5, 0, 1), A)
    a[..., 3] = A2; return a

def rebuilt(c, **kw):
    """Build a control again with other settings (a slider at mid-track, a toggle down, a button lit)."""
    lit = kw.pop("LIT", 0); SC.LIT = lit; before = set(bpy.data.objects.keys())
    SC.BUILD[c["k"]](dict(c, **kw)); SC.LIT = 0
    return sorted(set(bpy.data.objects.keys()) - before)
def drop(names):
    for n in names:
        o = bpy.data.objects.get(n)
        if o: bpy.data.objects.remove(o)

T1 = time.time(); ctl_objs = {id(c): objs for c, objs in zip(SPEC["controls"], SC.CTL_OBJS)}
for i, c in enumerate(SPEC["controls"]):
    k = c["k"]; lab = label_of(c, i)
    if ONLY and lab not in ONLY: continue
    pid = c.get("pid") or PIDS.get(lab); objs = [n for n in ctl_objs[id(c)] if n in MOVING_OBJS]; tk = time.time()
    if k == "knob" and pid not in KNOBLIKE:
        R = c["r"]; H = (5.0 if c["style"] == "porcelain" else min(0.95 * P.L(R), 6.5)) * M.PX
        box = square(c["x"], c["y"], R * 1.16 + 0.8 * H + 8)
        knob = [bpy.data.objects[n] for n in objs if n.startswith("knob")]
        st = frames(objs, box, 64, lambda f: [setattr(o.rotation_euler, "z", SC.ang(-135 + 270 * f / 63)) for o in knob])
        W = box[2] - box[0]; kit_strip(f"{slug(lab)}_knob_filmstrip_{W}x64.png", st)
        img = asset(f"knob_{slug(lab)}", to_bay(st, 64))
        man(slug(lab), "knob" if R >= 60 else "knob_small", c.get("label") or "", c["x"], c["y"], R)
        bx, by = bay(c["x"], c["y"]); row("knob", pid, bx, by, img, round(W * S2), R * S2 / 2 + 2)
    elif k == "step":
        R = c["r"]; n = len(c["pos"]); sp = c.get("span", 120)
        box = square(c["x"], c["y"], R * 1.3 + 0.8 * 0.75 * P.L(R) * M.PX + 14)
        bar = [bpy.data.objects[n_] for n_ in objs]
        st = frames(objs, box, n, lambda f: [setattr(o.rotation_euler, "z", SC.ang(-sp / 2 + sp * f / max(n - 1, 1) + c.get("rot", 0))) for o in bar])
        W = box[2] - box[0]; kit_strip(f"{slug(lab)}_selector_{W}x{n}.png", st)
        img = asset(f"sel_{slug(lab)}", to_bay(st, n)); bx, by = bay(c["x"], c["y"])
        man(slug(lab), "selector", lab, c["x"], c["y"], R)
        if pid in KNOBLIKE: row("knob", pid, bx, by, img, round(W * S2), R * S2 / 2 + 3)
        else: row("sel", pid, bx, by, img, round(W * S2), R * S2 / 2 + 3, range(n))
    elif k in ("vslider", "hslider"):
        vert = k == "vslider"; cw, ch = c["cw"], c["ch"]
        if vert: x, y = c["x"], (c["y0"] + c["y1"]) / 2
        else: x, y = (c["x0"] + c["x1"]) / 2, c["y"]
        drop(objs); objs = rebuilt(c, v=0.5)
        box = square(x, y, max(cw, ch) / 2 + 0.8 * 3.2 * M.PX + 8)
        st = frames(objs, box, 1, lambda f: None)
        W = box[2] - box[0]; kit_strip(f"{slug(lab)}_slider_cap_{W}.png", st)
        img = asset(f"cap_{slug(lab)}", to_bay(st, 1))
        if vert: (ax, ay), (bx2, by2) = bay(c["x"], c["y1"]), bay(c["x"], c["y0"])
        else: (ax, ay), (bx2, by2) = bay(c["x0"], c["y"]), bay(c["x1"], c["y"])
        man(slug(lab), k, lab, x, y, ((c["y1"] - c["y0"]) if vert else (c["x1"] - c["x0"])) / 2)
        row("slider", pid, ax, ay, img, round(W * S2), max(cw, ch) * S2 / 4 + 2, dx=bx2 - ax, dy=by2 - ay)
    elif k in ("toggle", "button"):
        R = c.get("r", 20); TS = c.get("ts", 1.0); box = square(c["x"], c["y"], 120 * max(TS, 1) if k == "toggle" else R * 1.2 + 34)
        drop(objs); strips = []
        for v in (0, 1):
            new = rebuilt(c, v=v) if k == "toggle" else rebuilt(c, LIT=v)
            strips.append(frames(new, box, 1, lambda f: None)); drop(new)
        st = np.concatenate(strips, 0); W = box[2] - box[0]
        kit_strip(f"{slug(lab)}_{k}_{W}x2.png", st)
        img = asset(f"{k}_{slug(lab)}", to_bay(st, 2)); bx, by = bay(c["x"], c["y"])
        man(slug(lab), k, lab, c["x"], c["y"], R)
        row(k, pid, bx, by, img, round(W * S2), 9.0 * TS if k == "toggle" else R * S2 / 2 + 2)
    elif k == "vu":
        nd = [bpy.data.objects[n] for n in NEEDLE]; box = square(c["x"], c["y"], c["face"] + 4)
        st = frames(NEEDLE, box, 64, lambda f: [setattr(o.rotation_euler, "z", SC.ang(-42 + 84 * f / 63)) for o in nd], catch=False)
        W = box[2] - box[0]; yy, xx = np.mgrid[0:W, 0:W] + 0.5
        st[..., 3] *= np.tile(np.clip((c["face"] + 3 - np.hypot(xx - W / 2, yy - W / 2)) / 1.5, 0, 1), (64, 1))
        kit_strip(f"meter_{W}x64.png", st); img = asset("meter", to_bay(st, 64))
        man("meter", "meter", "", c["x"], c["y"], c["face"]); bx, by = bay(c["x"], c["y"])
        row("dial", None, bx, by, img, round(W * S2), 0, src="mod", k=0, lo=0, hi=20, curve=1, flicker=True)
    elif k == "reliquary":
        rl = [bpy.data.objects[n] for n in PLATE_OBJS if n.startswith("reel")]; base = [o.rotation_euler.z for o in rl]
        box = (c["wx0"] - 2, c["ys"] - 2, c["wx1"] + 2, c["wbot"] + 2)
        st = frames(NEEDLE, box, 32, lambda f: [setattr(o.rotation_euler, "z", b0 - math.radians(120 * f / 32)) for o, b0 in zip(rl, base)], catch=False)
        for o, b0 in zip(rl, base): o.rotation_euler.z = b0
        W = box[2] - box[0]; kit_strip(f"reels_{W}x{box[3] - box[1]}x32.png", st); img = asset("reels", to_bay(st, 32))
        cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
        man("reels", "reels", "", cx, cy, W / 2); bx, by = bay(cx, cy)
        row("spin", None, bx, by, img, round(W * S2), 0, src="level", k=0, lo=-60, hi=0, n=32)
    elif k == "meter":
        nd = [bpy.data.objects[n] for n in ctl_objs[id(c)] if n in NEEDLE]; names = [o.name for o in nd]
        a0, a1 = c.get("a0", -42), c.get("a1", 42); shape = c.get("shape", "circle")
        if shape == "circle": box = square(c["x"], c["y"], c["face"] + 4)
        elif shape == "rect": box = tuple(int(round(v)) for v in c["rect"])
        else:
            px_, py_ = c["pivot"]; r0, r1, b0, b1 = c["fan"]
            ol = heroes.circle_pts(px_, py_, r1 + 2, 64, b0, b1) + heroes.circle_pts(px_, py_, max(r0 - 2, 2), 16, b1, b0)
            xs_, ys_ = zip(*ol); box = (int(min(xs_)) - 2, int(min(ys_)) - 2, int(max(xs_)) + 3, int(max(ys_)) + 3)
        st = frames(names, box, 64, lambda f: [setattr(o.rotation_euler, "z", SC.ang(a0 + (a1 - a0) * f / 63)) for o in nd], catch=False)
        W, H = box[2] - box[0], box[3] - box[1]
        if shape == "circle":
            yy, xx = np.mgrid[0:W, 0:W] + 0.5
            st[..., 3] *= np.tile(np.clip((c["face"] + 3 - np.hypot(xx - W / 2, yy - W / 2)) / 1.5, 0, 1), (64, 1))
        mid_ = c.get("id", "meter")
        kit_strip(f"meter_{mid_}_{W}x{H}x64.png", st); img = asset(f"meter_{mid_}", to_bay(st, 64))
        cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
        man(f"meter_{mid_}", "meter", "", cx, cy, max(W, H) / 2); bx, by = bay(cx, cy)
        s_ = c["src"]
        if W == H: row("dial", None, bx, by, img, round(W * S2), 0, src=s_[0], k=s_[1], lo=s_[2], hi=s_[3], curve=s_[4], flicker=c.get("flicker", False))
        else: row("dial", None, bx, by, img, 0, 0, src=s_[0], k=s_[1], lo=s_[2], hi=s_[3], curve=s_[4], n=64, flicker=c.get("flicker", False))
    elif c.get("anim"):
        A = c["anim"]; names = [n for n in ctl_objs[id(c)] if n in NEEDLE]; ob = [bpy.data.objects[n] for n in names]
        base = [(o.location.copy(), o.rotation_euler.z, o.scale.copy()) for o in ob]
        n = A["n"]; box = tuple(int(round(v)) for v in A["box"])
        def pose(f, ob=ob, base=base, A=A, n=n):
            t = f / max(n - 1, 1)
            for o, (L0, r0, s0) in zip(ob, base):
                if A["mode"] == "rot": o.rotation_euler.z = SC.ang(A["a0"] + (A["a1"] - A["a0"]) * t)
                elif A["mode"] == "move":
                    o.location = (L0.x + P.L(A["dx"]) * t, L0.y - P.L(A["dy"]) * t, L0.z)
                    g = 1 + (A.get("s1", 1) - 1) * t; o.scale = (s0.x * g, s0.y * g, s0.z * g)
                elif A["mode"] == "scale":
                    g = A["s0"] + (A["s1"] - A["s0"]) * t; o.scale = (g, g, g)
        st = frames(names, box, n, pose, catch=False)
        for o, (L0, r0, s0) in zip(ob, base): o.location, o.rotation_euler.z, o.scale = L0, r0, s0
        W, H = box[2] - box[0], box[3] - box[1]
        kit_strip(f"{k}_{W}x{H}x{n}.png", st); img = asset(f"anim_{k}", to_bay(st, n))
        cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
        man(k, k, "", cx, cy, max(W, H) / 2); bx, by = bay(cx, cy)
        s_ = A["src"]; row("dial", None, bx, by, img, 0, 0, src=s_[0], k=s_[1], lo=s_[2], hi=s_[3], curve=s_[4], n=n, flicker=A.get("flicker", False))
    if time.time() - tk > 1: print(f"  {k} {lab}: {round(time.time() - tk)} s", flush=True)
print("frames", round(time.time() - T1), "s", flush=True)

# ================= 3. the lamps and flames lit: glows over the dark plate =================
if ONLY: print("done", NAME, "(only", ",".join(ONLY) + ")", round(time.time() - T0), "s"); sys.exit(0)   # a re-render of some controls: the plate, glows and rows stay as they are
T2 = time.time()
sc, LP, _, _ = build(1); show(LP); no_border()
LIT = png_render(128)
layer("emission", np.concatenate([np.clip(LIT[..., :3] - COMP[..., :3], 0, 1), COMP[..., 3:]], -1)) if not ONLY else None
def glow(name, box, feather, disc=False):
    """The lit plate in a feathered patch: drawn at opacity = the reading over the dark plate, it lights what the lamp lights."""
    x0, y0, x1, y1 = (int(round(v)) for v in box); a = LIT[y0:y1, x0:x1].copy()
    yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32) + 0.5
    if disc: m = np.clip(((x1 - x0) / 2 - np.hypot(xx - (x0 + x1) / 2, yy - (y0 + y1) / 2)) / feather, 0, 1)
    else: m = np.clip(np.minimum.reduce([xx - x0, x1 - xx, yy - y0, y1 - yy]) / feather, 0, 1)
    a[..., 3] = m * LIT[y0:y1, x0:x1, 3]
    kit_strip(f"glow_{name}.png", a)
    return asset(f"glow_{name}", to_bay(a)), bay((x0 + x1) / 2, (y0 + y1) / 2)
li = 0
for c in SPEC["controls"]:
    k = c["k"]
    if k == "lamp":
        R = c["r"] + 18; img, (bx, by) = glow(f"lamp{li}", (c["x"] - R, c["y"] - R, c["x"] + R, c["y"] + R), 6, True)
        s = c.get("src") or (LAMPSRC[li] if li < len(LAMPSRC) else ("mod", 0, 0, 1, 0))
        row("glow", None, bx, by, img, src=s[0], k=s[1], lo=s[2], hi=s[3], curve=s[4])
        MAN_LED.append(dict(id=f"led{li}", x1x=round(c["x"] / 2, 1), y1x=round(c["y"] / 2, 1), r1x=round(c["r"] / 2, 1))); li += 1
    elif k == "glow":
        x0, y0, x1, y1 = c["box"]; gid = c.get("id", f"g{li}")
        img, (bx, by) = glow(gid, (x0, y0, x1, y1), c.get("feather", 8), c.get("disc", False)); s = c["src"]
        row("glow", None, bx, by, img, src=s[0], k=s[1], lo=s[2], hi=s[3], curve=s[4], flicker=c.get("flicker", False))
        MAN_LED.append(dict(id=gid, x1x=round((x0 + x1) / 4, 1), y1x=round((y0 + y1) / 4, 1), r1x=round((x1 - x0) / 4, 1)))
    elif k == "candles":
        y0 = min(c["ytop"]) - 78; y1 = c["ybase"] + 14; n = len(c["xs"])
        for j, x in enumerate(c["xs"]):
            img, (bx, by) = glow(f"candle{j}", (x - 32, y0, x + 32, y1), 7)
            row("glow", None, bx, by, img, src="mod", k=0, lo=j / n, hi=(j + 1) / n, flicker=True)
            MAN_LED.append(dict(id=f"candle{j}", x1x=round(x / 2, 1), y1x=round((c["ytop"][j] - 22) / 2, 1), r1x=round(c["w"] / 4, 1)))
    elif k == "barmeter":
        xc = (c["x0"] + c["x1"]) / 2; sw, sh = c["seg"]
        for j in range(c["n"]):
            y = c["y_first"] - j * c["pitch"]
            img, (bx, by) = glow(f"seg{j}", (xc - sw / 2 - 10, y - sh / 2 - 8, xc + sw / 2 + 10, y + sh / 2 + 8), 4)
            row("glow", None, bx, by, img, src="mod", k=0, lo=SEG_DB[j], hi=SEG_DB[j + 1])
            MAN_LED.append(dict(id=f"seg{j}", x1x=round(xc / 2, 1), y1x=round(y / 2, 1), r1x=round(sh / 4, 1)))
        man("gr", "meter", "", xc, (c["y0"] + c["y1"]) / 2, (c["y1"] - c["y0"]) / 2)
    elif k == "reliquary":
        jx, jy, jr = c["jewel"]; R = jr + 18
        img, (bx, by) = glow("jewel", (jx - R, jy - R, jx + R, jy + R), 6, True)
        row("glow", None, bx, by, img, src="mod", k=1, lo=0, hi=1)
        MAN_LED.append(dict(id="jewel", x1x=jx / 2, y1x=jy / 2, r1x=jr / 2))
print("glows", round(time.time() - T2), "s", flush=True)

if not ONLY:
    json.dump(dict(seed=3, render_size=[M.PW, M.PH], size_1x=[M.PW // 2, M.PH // 2], ppi_render=400, light="top-left",
                   layers=["albedo", "diffuse_light", "ao", "shadow", "specular", "soot", "composite"], controls=MAN_CTL, guilt_leds=MAN_LED),
              open(os.path.join(LAY, "manifest.json"), "w"), indent=2)
    json.dump(dict(id=MID, name=NAME, plate=PLATE, rows=ROWS, assets=ASSET_NAMES), open(os.path.join(OUT, "sanctum.json"), "w"), indent=1)
print("done", NAME, round(time.time() - T0), "s")
