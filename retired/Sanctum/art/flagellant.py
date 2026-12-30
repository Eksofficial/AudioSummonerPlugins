"""Flagellant's faceplate and parts: cracked iron, gold inlay, a brass meter with a parchment face, bone knobs with
carved runes, a chicken-head lever, a bat toggle, a confession button, a candle and five Guilt lamps.

Rendered at 4x the bay (146 x 500 points), saved at 2x. Run: python3 -I flagellant.py OUTDIR [seed]
"""
import sys, os, json
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sart as S
import sigils as G

OUT = sys.argv[1] if len(sys.argv) > 1 else "out"
SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 666
os.makedirs(OUT, exist_ok=True)
rng = S.Rng(SEED)
# PLATE_W=900 (the Blender pipeline's switch) renders the wide card: a 219 x 500 point bay, bolder controls and writing.
# Unset (or 600) renders the narrow card exactly as before.
WIDE = os.environ.get("PLATE_W", "600").strip() == "900"
BAY_W = 219 if WIDE else 146
K = 4                        # render scale (the bay is BAY_W x 500 points)
W, H = BAY_W * K, 500 * K
CX = W / 2

# ---- materials (linear light) ----
IRON = np.array([0.024, 0.022, 0.020]); RUST = np.array([0.060, 0.032, 0.018])
BRASS = np.array([0.40, 0.26, 0.095]); GOLD = np.array([0.50, 0.34, 0.12])
PARCH = np.array([0.58, 0.46, 0.28]); BONE = np.array([0.68, 0.55, 0.36])
WAX = np.array([0.30, 0.018, 0.012]); INK = np.array([0.035, 0.022, 0.015])

# ---- layout, in render pixels ----
L = dict(
    screws=[(60, 60), (W - 60, 60), (60, H - 60), (W - 60, H - 60)],
    title=(CX, 168), sigil=(CX, 282),
    meter=dict(x=CX, y=566, r=150),
    voice=dict(x=CX, y=916, r=28, arc=140),
    knobs=[dict(id="vow", label="VOW", x=170, y=1094, R=62, seal=True, collar=88),
           dict(id="penance", label="PENANCE", x=W - 170, y=1094, R=62, seal=True, collar=88),
           dict(id="omen", label="OMEN", x=170, y=1306, R=48, seal=False, collar=56),
           dict(id="absolution", label="ABSOLUTION", x=W - 170, y=1306, R=48, seal=False, collar=56),
           dict(id="tithe", label="TITHE", x=126, y=1494, R=34, seal=False, collar=40),
           dict(id="communion", label="COMMUNION", x=CX, y=1494, R=34, seal=False, collar=40),
           dict(id="veil", label="VEIL", x=W - 126, y=1494, R=34, seal=False, collar=40)],
    toggle=dict(x=118, y=1684, s=62), button=dict(x=CX, y=1684, s=62), candle=dict(x=W - 118, y=1690, r=26),
    guilt=[dict(x=CX + k * 54, y=1872 + 7 * (1 - (k / 2) ** 2), r=11) for k in (-2, -1, 0, 1, 2)],
)
LABEL = "IMFellEnglishSC.ttf"

# ---- sizes that are not in the layout (the narrow card's values; the wide card overrides them below) ----
# f*: how much a part grows; T: text sizes; the rest are offsets and strokes in render pixels
Z = dict(fk=1.0, fv=1.0, ft=1.0, fb=1.0, fm=1.0, fc=1.0, ff=1.0, fg=1.0,
         title_m=120, title_sp=2, sigil=44,
         rune=dict(gw=14, gh=24, x0=64, x1=78, y0=250, n=21, step=33, lw=2),
         knurl=140, dot=(3.8, 5.0), dot_r=0.80, fig_r=0.62, mrune=(10, 16), mrune_off=(10, 5, 8), mlw=2, mguilt_r=0.45,
         vt=(98, 116, 104, 100, 108), vlw=(4, 2), vhex=15, vsp=1.0,
         ktick=(4, 12), klw=2, krune=(8, 12, 4, 6), kgap=(34, 30), ksp=1.5,
         plab=50, bplab=50, psp=0.2,
         guilt_y=1812, guilt_sp=2)
T = dict(fig=17, mguilt=18, voice=21, kbig=30, ksmall=24, plate=22, guilt=26)

def knob_text(kb):
    """The size of a knob's label and its drop below the collar."""
    big = kb["collar"] - kb["R"] > 12
    if not WIDE: return (30 if kb["R"] > 40 else 24), Z["kgap"][0 if big else 1]
    return (T["kbig"] if big else (T["kmid"] if kb["R"] > 60 else T["ksmall"])), Z["kgap"][0 if big else 1]

if WIDE:
    fk, fv, ft, fb, fm = 1.4, 1.35, 1.4, 1.4, 1.25
    def kn(id_, label, x, y, R, collar): return dict(id=id_, label=label, x=x, y=y, R=R, seal=R > 80, collar=collar)
    Lb, Rb = W / 4 + 8, W - W / 4 - 8     # the two-knob rows: about a quarter in from each side
    Ls, Rs = 160, W - 160                 # the three-across rows
    yv, yb, ym, ys, yt = 968, 1015, 1318, 1548, 1750
    L = dict(
        screws=[(60, 60), (W - 60, 60), (60, H - 60), (W - 60, H - 60)],
        title=(CX, 158), sigil=(CX, 266),
        meter=dict(x=CX, y=550, r=188),
        voice=dict(x=CX, y=yv, r=38, arc=186),
        knobs=[kn("vow", "VOW", Lb, yb, 87, 123), kn("penance", "PENANCE", Rb, yb, 87, 123),
               kn("omen", "OMEN", Lb, ym, 67, 78), kn("absolution", "ABSOLUTION", Rb, ym, 67, 78),
               kn("tithe", "TITHE", Ls, ys, 48, 56), kn("communion", "COMMUNION", CX, ys, 48, 56),
               kn("veil", "VEIL", Rs, ys, 48, 56)],
        toggle=dict(x=165, y=yt, s=88), button=dict(x=CX, y=ym - 30, s=88), candle=dict(x=W - 165, y=1830, r=36),
        guilt=[dict(x=CX + k * 62, y=1842 + 10 * (1 - (k / 2) ** 2), r=15) for k in (-2, -1, 0, 1, 2)],
    )
    Z.update(fk=fk, fv=fv, ft=ft, fb=fb, fm=fm, fc=1.4, ff=1.25, fg=1.4,
             title_m=144, title_sp=3, sigil=48,
             rune=dict(gw=18, gh=31, x0=64, x1=82, y0=250, n=15, step=43, lw=3),
             knurl=176, dot=(3.8 * fm, 5.0 * fm), dot_r=0.835, fig_r=0.64, mrune=(10 * fm, 16 * fm), mrune_off=(10 * fm, 5 * fm, 8 * fm),
             mlw=3, mguilt_r=0.45,
             vt=tuple(v * fv for v in (98, 116, 104, 100, 108)), vlw=(5, 3), vhex=15 * fv, vsp=1.5,
             ktick=(4 * fk, 12 * fk), klw=3, krune=(8 * fk, 12 * fk, 4 * fk, 6 * fk), kgap=(44, 40), ksp=1.5,
             plab=72, bplab=46, psp=0.5,
             guilt_y=1790, guilt_sp=3, vflat=(190, 118, 20))
    T = dict(fig=30, mguilt=30, voice=36, kbig=48, kmid=46, ksmall=40, plate=36, guilt=44)

def panel():
    hgt = 1.4 * S.fbm(rng, (H, W), (1.5, 5, 16, 60), (0.25, 0.3, 0.3, 0.15))
    hgt += 0.28 * S.blur(rng.r.randn(H, W), 0.7)
    # pits
    pits = (S.blur(rng.r.randn(H, W), 1.2) > 0.55).astype(float)
    hgt -= 1.5 * S.blur(pits, 1.0)
    yy, xx = np.mgrid[0:H, 0:W]
    # the plate: rounded corners, a rolled edge
    rc = 26
    qx = np.clip(np.minimum(xx, W - 1 - xx), 0, None); qy = np.clip(np.minimum(yy, H - 1 - yy), 0, None)
    cornerd = np.where((qx < rc) & (qy < rc), rc - np.hypot(rc - qx, rc - qy), np.minimum(qx, qy))
    alpha = np.clip(cornerd - 2 + 0.5, 0, 1)
    edge = np.clip(cornerd, 0, None)
    hgt -= 7.0 * np.clip(1 - edge / 10, 0, 1) ** 2

    gold = np.zeros((H, W)); brass = np.zeros((H, W)); bh = np.zeros((H, W))   # brass parts and their height
    bright = np.zeros((H, W))   # inlay that is polished brighter (the small labels)
    ink = np.zeros((H, W)); parch = np.zeros((H, W)); bone = np.zeros((H, W)); red = np.zeros((H, W))
    caps = np.zeros((H, W))   # the knob caps' height (for their shadows on the plate only)

    # border: two gold lines, cut round the screws
    m = S.canvas(W, H); d = ImageDraw.Draw(m)
    for ins, wd in ((30, 3), (40, 2)):
        d.rounded_rectangle([ins, ins, W - 1 - ins, H - 1 - ins], radius=10, outline=255, width=wd)
    border = S.arr(m)
    for sx, sy in L["screws"]: border *= 1 - S.disc(W, H, sx, sy, 40)
    for sx, sy in L["screws"]:
        border = np.maximum(border, S.ring(W, H, sx, sy, 38, 40.5))
        border *= 1 - (np.abs(xx - sx) < 60) * (np.abs(yy - sy) < 60) * (np.hypot(xx - sx, yy - sy) < 37)
    gold = np.maximum(gold, border * (np.minimum(np.abs(xx - CX), 9e9) >= 0))

    # title, sigil
    tx, ty = L["title"]
    f = S.font(LABEL, 10); dd = ImageDraw.Draw(S.canvas(4, 4))
    size = 10
    while dd.textlength("FLAGELLANT", font=S.font(LABEL, size + 2)) + 9 * Z["title_sp"] < W - Z["title_m"]: size += 2
    gold = np.maximum(gold, S.text(W, H, "FLAGELLANT", tx, ty, size, LABEL, spacing=Z["title_sp"]))
    sx, sy = L["sigil"]
    sig, eye = G.sigil_mask("eye", W, H, sx, sy, Z["sigil"], rng)
    eye = eye * (eye > 0)
    # rune columns
    rc_ = Z["rune"]
    glyphs = S.rune_glyphs(rng, 48, rc_["gw"], rc_["gh"])
    segs = []
    for col, x0 in ((0, rc_["x0"]), (1, W - rc_["x1"])):
        y = rc_["y0"]
        for i in range(rc_["n"]):
            g = glyphs[(i + col * rc_["n"]) % len(glyphs)]
            segs += [((x0 + a[0], y + a[1]), (x0 + b[0], y + b[1])) for a, b in g]
            y += rc_["step"]
    gold = np.maximum(gold, S.lines(W, H, segs, rc_["lw"]))

    # meter: a recess, a knurled brass bezel, a parchment face, red enamel dots, runes and figures
    me = L["meter"]; mx, my, mr = me["x"], me["y"], me["r"]
    dist = np.hypot(xx - mx, yy - my); ang = np.arctan2(xx - mx, -(yy - my))
    face = dist < mr * 0.82
    hgt = np.where(dist < mr + 2, -16.0 + 0.4 * S.fbm(rng, (H, W), (2, 8, 30, 80)), hgt)
    bez = (dist >= mr * 0.80) & (dist <= mr)
    t = np.clip((dist - mr * 0.80) / (mr * 0.20), 0, 1)
    prof = 14 + 9 * np.sin(np.pi * np.clip(t * 1.1, 0, 1)) - 4 * (t > 0.7) * ((t - 0.7) / 0.3) ** 2
    knurl = (t > 0.62) * 1.6 * np.cos(ang * Z["knurl"])
    bh = np.where(bez, prof + knurl, bh); brass = np.maximum(brass, bez.astype(float))
    parch = np.maximum(parch, face.astype(float))
    fr = mr * 0.80
    dots = []
    for i in range(16):
        a = np.deg2rad(-58 + 116 * i / 15)
        rr = fr * Z["dot_r"]
        dots.append(S.disc(W, H, mx + rr * np.sin(a), my - rr * np.cos(a), Z["dot"][0] if i % 5 else Z["dot"][1]))
    red = np.maximum(red, np.max(dots, axis=0))
    # figures for the gain reduction: 0 3 6 10 20 dB
    for v, lab in ((0, "0"), (3, "3"), (6, "6"), (10, "10"), (20, "20")):
        a = np.deg2rad(-58 + 116 * (np.log1p(v) / np.log1p(20)))
        rr = fr * Z["fig_r"]
        ink = np.maximum(ink, S.text(W, H, lab, mx + rr * np.sin(a), my - rr * np.cos(a), T["fig"], "SpectralMedium.ttf"))
    rg = S.rune_glyphs(rng, 12, *Z["mrune"])
    segs = []
    for i, g in enumerate(rg):
        a = 2 * np.pi * i / 12 + 0.26
        rr = fr * 0.93 - Z["mrune_off"][0]
        cxg, cyg = mx + rr * np.sin(a) - Z["mrune_off"][1], my - rr * np.cos(a) - Z["mrune_off"][2]
        if abs(np.rad2deg((a + np.pi) % (2 * np.pi) - np.pi)) < 70: continue
        segs += [((cxg + p[0], cyg + p[1]), (cxg + q[0], cyg + q[1])) for p, q in g]
    ink = np.maximum(ink, S.lines(W, H, segs, Z["mlw"]))
    ink = np.maximum(ink, S.text(W, H, "GUILT", mx, my + fr * Z["mguilt_r"], T["mguilt"], LABEL, spacing=2))
    ink *= face; red *= face

    # voice: labels on an arc, ticks, a brass boss for the lever
    vo = L["voice"]; vx, vy = vo["x"], vo["y"]
    for lab, a in (("MONK", -48), ("ZEALOT", 0), ("HERETIC", 48)):
        ar = np.deg2rad(a)
        t0, t1, t2, t3, t4 = Z["vt"]
        if WIDE:      # the words set level (easier to read at size): ZEALOT over the top stop, the others out past their ticks
            vtop, vside, vgap = Z["vflat"]
            tw = dd.textlength(lab, font=S.font(LABEL, T["voice"])) + Z["vsp"] * (len(lab) - 1)
            lx = vx if a == 0 else vx + t1 * np.sin(ar) + np.sign(a) * (vgap + tw / 2)
            gold = np.maximum(gold, S.text(W, H, lab, lx, vy - (vtop if a == 0 else vside), T["voice"], LABEL, spacing=Z["vsp"]))
        else:
            gold = np.maximum(gold, S.arc_text(W, H, lab, vx, vy, vo["arc"], a, T["voice"], LABEL, spacing=Z["vsp"]))
        gold = np.maximum(gold, S.lines(W, H, [((vx + t0 * np.sin(ar), vy - t0 * np.cos(ar)), (vx + t1 * np.sin(ar), vy - t1 * np.cos(ar)))], Z["vlw"][0]))
        gold = np.maximum(gold, S.disc(W, H, vx + t2 * np.sin(ar), vy - t2 * np.cos(ar), 6.5) * 0)
    for k in range(13):                       # a fine scale between the stops
        a = np.deg2rad(-48 + 8 * k)
        if k % 6: gold = np.maximum(gold, S.lines(W, H, [((vx + t3 * np.sin(a), vy - t3 * np.cos(a)), (vx + t4 * np.sin(a), vy - t4 * np.cos(a)))], Z["vlw"][1]))
    db = np.hypot(xx - vx, yy - vy)
    boss = db < vo["r"]
    bh = np.where(boss, 5 + 5 * np.sqrt(np.clip(1 - (db / vo["r"]) ** 2, 0, 1)), bh); brass = np.maximum(brass, boss.astype(float))
    hexn = np.maximum.reduce([np.abs((xx - vx) * np.cos(a) + (yy - vy) * np.sin(a)) for a in np.deg2rad([0, 60, 120])]) < Z["vhex"]
    bh = np.where(hexn, 12.0, bh)

    # knobs: collars on the plate, and each cap's height for its shadow
    for kb in L["knobs"]:
        x, y, R, cr = kb["x"], kb["y"], kb["R"], kb["collar"]
        dk = np.hypot(xx - x, yy - y); ak = np.arctan2(xx - x, -(yy - y))
        col = (dk <= cr) & (dk >= R - 2)
        tt = np.clip((dk - R) / max(1, cr - R), 0, 1)
        bh = np.where(col, (4 + 3 * np.sin(np.pi * tt) + (cr - R > 12) * 0.0) * Z["fk"], bh)
        brass = np.maximum(brass, col.astype(float))
        if cr - R > 12:   # the big collars carry runes and ticks
            segs = []
            gl = S.rune_glyphs(rng, 18, Z["krune"][0], Z["krune"][1])
            for i in range(18):
                a = -np.deg2rad(135) + np.deg2rad(270) * i / 17
                rr = (R + cr) / 2
                gx, gy = x + rr * np.sin(a), y - rr * np.cos(a)
                for p, q in gl[i]:
                    ca, sa = np.cos(a), np.sin(a)
                    o1, o2 = Z["krune"][2], Z["krune"][3]
                    P = [(gx + (u - o1) * ca - (v - o2) * sa, gy + (u - o1) * sa + (v - o2) * ca) for u, v in (p, q)]
                    segs.append(tuple(P))
            ink = np.maximum(ink, S.lines(W, H, segs, Z["klw"]) * col)
        else:
            segs = []
            for i in range(11):
                a = -np.deg2rad(135) + np.deg2rad(270) * i / 10
                k0, k1 = Z["ktick"]
                segs.append(((x + (cr + k0) * np.sin(a), y - (cr + k0) * np.cos(a)), (x + (cr + k1) * np.sin(a), y - (cr + k1) * np.cos(a))))
            gold = np.maximum(gold, S.lines(W, H, segs, Z["klw"]))
        caps = np.maximum(caps, np.where(dk < R, np.where(dk < 0.80 * R, 0.54 * R, np.where(dk < 0.84 * R, 0.36 * R, 0.30 * R)), 0))
        tsz, tgap = knob_text(kb)
        gold = np.maximum(gold, S.text(W, H, kb["label"], x, y + cr + tgap, tsz, LABEL, spacing=Z["ksp"]))

    # toggle and button plates, the candle cup
    for key, lab in (("toggle", "SACRIFICE"), ("button", "CONFESSION")):
        p = L[key]; x, y, s = p["x"], p["y"], p["s"]
        f_ = Z["ft"] if key == "toggle" else Z["fb"]
        sq = (np.abs(xx - x) < s / 2) & (np.abs(yy - y) < s / 2)
        e = np.minimum(s / 2 - np.abs(xx - x), s / 2 - np.abs(yy - y))
        bh = np.where(sq, (3 + 3 * np.clip(e / (6 * f_), 0, 1)) * f_, bh); brass = np.maximum(brass, sq.astype(float))
        for qx_, qy_ in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
            sc = S.disc(W, H, x + qx_ * (s / 2 - 9 * f_), y + qy_ * (s / 2 - 9 * f_), 3.5 * f_)
            bh -= 2.0 * f_ * sc
        if key == "toggle":
            dn = np.hypot(xx - x, yy - y)
            hexn = np.maximum.reduce([np.abs((xx - x) * np.cos(a) + (yy - y) * np.sin(a)) for a in np.deg2rad([0, 60, 120])]) < 14 * f_
            bh = np.where(hexn, 11.0 * f_, bh); bh = np.where(dn < 8 * f_, 6.0 * f_, bh)
        else:
            dn = np.hypot(xx - x, yy - y)
            bh = np.where(dn < 24 * f_, (2.0 - 2.0 * (dn < 22 * f_)) * f_, bh)
        lab_m = S.text(W, H, lab, x, y + s / 2 + (Z["plab"] if key == "toggle" else Z["bplab"]), T["plate"], LABEL, spacing=Z["psp"])
        gold = np.maximum(gold, lab_m); bright = np.maximum(bright, lab_m)
    c = L["candle"]; x, y, r = c["x"], c["y"], c["r"]
    dc = np.hypot(xx - x, yy - y)
    fc_ = Z["fc"]
    cup = (dc < r + 8 * fc_) & (dc >= r - 4 * fc_)
    bh = np.where(cup, (8 + 4 * np.sin(np.pi * np.clip((dc - r + 4 * fc_) / (12 * fc_), 0, 1))) * fc_, bh); brass = np.maximum(brass, cup.astype(float))
    wax = dc < r - 4 * fc_
    hgt = np.where(wax, (3 + 1.5 * np.clip(1 - dc / (r - 4 * fc_), 0, 1) - 3 * (dc < 3 * fc_)) * fc_, hgt); bone = np.maximum(bone, wax.astype(float))
    gold = np.maximum(gold, S.text(W, H, "GUILT", CX, Z["guilt_y"], T["guilt"], LABEL, spacing=Z["guilt_sp"]))

    # Guilt lamps: brass bezels, dark red glass
    for g in L["guilt"]:
        dl = np.hypot(xx - g["x"], yy - g["y"])
        bz = (dl < g["r"] + 5 * Z["fg"]) & (dl >= g["r"])
        bh = np.where(bz, (6.0 + 1.5 * np.sin(np.pi * (dl - g["r"]) / (5 * Z["fg"]))) * Z["fg"], bh); brass = np.maximum(brass, bz.astype(float))
        dome = dl < g["r"]
        hgt = np.where(dome, (4 + 5 * np.sqrt(np.clip(1 - (dl / g["r"]) ** 2, 0, 1))) * Z["fg"], hgt); red = np.maximum(red, dome * 2.0)

    # screws: domed brass with a cross
    for sx_, sy_ in L["screws"]:
        ds = np.hypot(xx - sx_, yy - sy_)
        hd = ds < 20
        hs = 6 + 7 * np.sqrt(np.clip(1 - (ds / 20) ** 2, 0, 1))
        a0 = rng.r.uniform(0, np.pi)
        slot = np.minimum(np.abs((xx - sx_) * np.cos(a0) + (yy - sy_) * np.sin(a0)), np.abs(-(xx - sx_) * np.sin(a0) + (yy - sy_) * np.cos(a0))) < 2.2
        hs = hs - 5 * (slot & hd)
        bh = np.where(hd, hs, bh); brass = np.maximum(brass, hd.astype(float))
        hgt = np.where((ds < 23) & ~hd, -2.0, hgt)

    # cracks
    m = S.canvas(W, H); d = ImageDraw.Draw(m)
    def crack(x, y, a, n, wd):
        for i in range(n):
            a += rng.r.randn() * 0.4; st = rng.r.uniform(8, 20)
            nx, ny = x + np.cos(a) * st, y + np.sin(a) * st
            d.line([x, y, nx, ny], fill=255, width=wd if i < n * 0.6 else 1); x, y = nx, ny
            if rng.r.rand() < 0.1: crack(x, y, a + rng.r.choice([-1, 1]) * 0.9, n // 3, 1)
    for _ in range(6):
        side = rng.r.randint(4)
        x, y = [(rng.r.uniform(60, W - 60), 8), (rng.r.uniform(60, W - 60), H - 8), (8, rng.r.uniform(200, H - 200)), (W - 8, rng.r.uniform(200, H - 200))][side]
        crack(x, y, [np.pi / 2, -np.pi / 2, 0, np.pi][side] + rng.r.randn() * 0.3, rng.r.randint(10, 24), 2)
    cracks = S.arr(m) * (brass < 0.5) * (parch < 0.5)

    m = S.canvas(W, H); d = ImageDraw.Draw(m)
    for _ in range(900):
        side = rng.r.randint(5)
        if side < 4:
            x, y = [(rng.r.uniform(0, W), rng.r.exponential(28)), (rng.r.uniform(0, W), H - rng.r.exponential(28)),
                    (rng.r.exponential(28), rng.r.uniform(0, H)), (W - rng.r.exponential(28), rng.r.uniform(0, H))][side]
        else:
            sx_, sy_ = L["screws"][rng.r.randint(4)]; a = rng.r.uniform(0, 2 * np.pi); rr = 26 + rng.r.exponential(14)
            x, y = sx_ + rr * np.cos(a), sy_ + rr * np.sin(a)
        b = rng.r.uniform(0, np.pi); L_ = rng.r.uniform(4, 26)
        d.line([x, y, x + L_ * np.cos(b), y + L_ * np.sin(b)], fill=int(rng.r.uniform(80, 255)), width=1)
    scratch = S.arr(m) * (brass < 0.5) * (parch < 0.5)
    # ---- heights together ----
    gold = np.clip(gold, 0, 1) * (brass < 0.5)
    hgt = hgt - 1.8 * S.blur(gold, 1.4) + 1.4 * S.blur(gold, 0.5) + 0.8 * S.blur(bright, 0.5) - 4.0 * S.blur(cracks, 0.8)
    hgt = G.engrave(hgt, sig)
    gold = np.maximum(gold, sig)
    hgt = hgt - 0.6 * S.blur(scratch, 0.5)
    hgt = np.where(brass > 0.5, bh, hgt)
    hgt = np.where(parch > 0.5, hgt - 0.3 * ink, hgt)
    hgt = np.where(red > 0.5, hgt + 0.8 * (red < 1.5), hgt)
    hgt = S.blur(hgt, 0.6)

    # ---- colour ----
    var = S.fbm(rng, (H, W), (4, 16, 50, 140))
    alb = IRON[None, None] * (1.0 + 0.35 * var)[..., None]
    rust = np.clip(S.fbm(rng, (H, W), (10, 30, 90, 200)) * 1.6 - 0.35, 0, 1)
    alb = alb * (1 - rust[..., None] * 0.6) + RUST[None, None] * rust[..., None] * 0.6
    wear = np.clip(1 - edge / 22, 0, 1) * np.clip(S.fbm(rng, (H, W), (2, 6, 20, 40)) + 0.3, 0, 1)
    alb = alb + np.array([0.05, 0.045, 0.04]) * wear[..., None]
    alb = alb * (1 - 0.7 * S.blur(cracks, 1.0))[..., None]
    alb = alb + np.array([0.11, 0.10, 0.09]) * S.blur(scratch, 0.5)[..., None]
    gm = np.clip(gold * 1.2, 0, 1)
    gvar = np.clip(0.75 + 0.5 * S.fbm(rng, (H, W), (2, 6, 20, 60)), 0.3, 1.3)
    gvar = gvar * (1 + 0.45 * np.clip(bright * 1.2, 0, 1))
    alb = alb * (1 - gm[..., None]) + (GOLD[None, None] * gvar[..., None]) * gm[..., None]
    bvar = np.clip(0.8 + 0.45 * S.fbm(rng, (H, W), (3, 10, 30, 90)), 0.35, 1.3)
    bm = (brass > 0.5).astype(float)
    alb = alb * (1 - bm[..., None]) + BRASS[None, None] * bvar[..., None] * bm[..., None]
    pv = np.clip(0.85 + 0.3 * S.fbm(rng, (H, W), (6, 20, 60, 120)), 0.4, 1.2)
    vign = np.clip(1 - 0.45 * np.clip((dist - fr * 0.55) / (fr * 0.45), 0, 1) ** 2, 0, 1)
    pm = (parch > 0.5).astype(float)
    alb = alb * (1 - pm[..., None]) + (PARCH[None, None] * (pv * vign)[..., None]) * pm[..., None]
    alb = np.where((pm * ink > 0.3)[..., None], INK[None, None], alb)
    rm = (red > 0.5).astype(float)
    redc = np.where((red > 1.5)[..., None], np.array([0.09, 0.006, 0.004])[None, None], np.array([0.30, 0.012, 0.01])[None, None])
    alb = alb * (1 - rm[..., None]) + redc * rm[..., None]
    wm = (bone > 0.5).astype(float)
    alb = alb * (1 - wm[..., None]) + np.array([0.62, 0.55, 0.40])[None, None] * wm[..., None]

    spec = 0.10 + 0.9 * bm + 0.55 * gm + 0.6 * rm - 0.07 * pm
    shin = 16 + 30 * bm + 16 * gm + 40 * rm
    shadow = S.cast_shadow(hgt + caps)
    occl = S.ao(hgt + caps)
    col = S.light(hgt, alb, spec, shin, shadow=shadow, occl=occl)
    # soot settles in the corners and along the cracks (a fixed bed; the Guilt soot is a layer of its own)
    soot = np.clip(S.blur(1 - np.clip(edge / 90, 0, 1), 22) * 0.8 + 0.7 * S.blur(cracks, 6) * 3, 0, 1)
    cq = np.clip(1 - np.minimum(np.hypot(np.minimum(xx, W - xx), np.minimum(yy, H - yy)) / 150, 1), 0, 1) ** 1.5   # the corners
    soot = np.clip(soot + 0.6 * cq * np.clip(0.6 + S.fbm(rng, (H, W), (6, 20, 60, 120)), 0, 1.4), 0, 1)
    col = col * (1 - 0.48 * soot[..., None])
    col = col * S.pool(W, H)[..., None]
    col = np.clip(1.18 * col ** 1.14, 0, 1)        # deeper blacks, the lights kept
    out = np.dstack([col, alpha])
    guilt_soot = np.clip(0.55 * S.fbm(rng, (H, W), (8, 30, 90, 200)) + 0.6 + 1.5 * S.blur(cracks, 8) - 0.25, 0, 1) * np.clip(1 - edge / 260, 0.25, 1)
    return out, eye, guilt_soot * alpha, caps

# a carved rune for each cap, as strokes in a unit box (x 0..1 across, y 0..1 down)
RUNES = {
    "vow":        [((0.5, 0.0), (0.5, 1.0)), ((0.5, 0.42), (0.12, 0.05)), ((0.5, 0.42), (0.88, 0.05))],            # algiz
    "penance":    [((0.3, 0.0), (0.3, 1.0)), ((0.3, 0.25), (0.78, 0.5)), ((0.78, 0.5), (0.3, 0.75))],              # thurs
    "omen":       [((0.25, 0.0), (0.25, 1.0)), ((0.25, 0.0), (0.75, 0.22)), ((0.25, 1.0), (0.75, 0.78)),
                   ((0.75, 0.22), (0.75, 0.38)), ((0.75, 0.78), (0.75, 0.62))],                                     # perthro
    "absolution": [((0.5, 0.0), (0.12, 0.38)), ((0.5, 0.0), (0.88, 0.38)), ((0.12, 0.38), (0.88, 1.0)), ((0.88, 0.38), (0.12, 1.0))],  # othala
    "tithe":      [((0.3, 0.0), (0.3, 1.0)), ((0.3, 0.12), (0.8, 0.0)), ((0.3, 0.42), (0.8, 0.28))],               # fehu
    "communion":  [((0.15, 0.0), (0.15, 1.0)), ((0.85, 0.0), (0.85, 1.0)), ((0.15, 0.0), (0.85, 0.55)), ((0.85, 0.0), (0.15, 0.55))],  # mannaz
    "veil":       [((0.1, 0.15), (0.1, 0.85)), ((0.9, 0.15), (0.9, 0.85)), ((0.1, 0.15), (0.9, 0.85)), ((0.1, 0.85), (0.9, 0.15))],  # dagaz
}
ENAMEL = np.array([0.42, 0.016, 0.012])

def knob_strip(R, rune, frames=64):
    """A bone cap on a fluted brass skirt: a stepped top, a recessed centre with a carved rune, one pointer style for every
    knob (a red enamel line across the bone ring and a filed notch in the skirt), wear on everything that stands proud.
    Frames from 7 o'clock to 5 o'clock (270 degrees)."""
    n = int(2 * R + 12); n += n % 2
    c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    X, Y = xx - c, yy - c
    r = np.hypot(X, Y)
    tex = S.fbm(rng, (n * 2, n * 2), (1.5, 4, 12, 30)); grain = S.blur(rng.r.randn(n * 2, n * 2), 0.8)
    pits = np.clip(S.blur(rng.r.randn(n * 2, n * 2), 1.0) * 3 - 2.2, 0, 1)
    # scratches in the cap's own frame (they turn with it)
    m = Image.new("L", (n * 2, n * 2), 0); d = ImageDraw.Draw(m)
    for _ in range(int(R * 0.9)):
        a = rng.r.uniform(0, 2 * np.pi); rr = rng.r.uniform(0.3, 1.0) * R
        x0, y0 = n + rr * np.cos(a), n + rr * np.sin(a); b = a + np.pi / 2 + rng.r.randn() * 0.6; L_ = rng.r.uniform(3, 0.35 * R)
        d.line([x0, y0, x0 + L_ * np.cos(b), y0 + L_ * np.sin(b)], fill=int(rng.r.uniform(90, 255)), width=1)
    scr = S.arr(m)
    def sample(a, u, v):
        u = np.clip(u + n, 0, 2 * n - 2); v = np.clip(v + n, 0, 2 * n - 2)
        i, j = np.floor(v).astype(int), np.floor(u).astype(int); fu, fv = u - j, v - i
        return a[i, j] * (1 - fu) * (1 - fv) + a[i, j + 1] * fu * (1 - fv) + a[i + 1, j] * (1 - fu) * fv + a[i + 1, j + 1] * fu * fv
    flutes = 32 if R > 55 * Z["fk"] else (26 if R > 40 * Z["fk"] else 20)
    rb, rs, rr_ = 0.80 * R, 0.84 * R, 0.50 * R      # bone edge, the step, the recess
    strokes = RUNES[rune]
    strip = []
    for k in range(frames):
        rot = np.deg2rad(-135 + 270 * k / (frames - 1))
        u = X * np.cos(rot) + Y * np.sin(rot); v = -X * np.sin(rot) + Y * np.cos(rot)
        th = np.arctan2(u, -v)
        def seg(ax, ay, bx, by, w):
            px, py = u - ax, v - ay; dx, dy = bx - ax, by - ay
            t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1)
            return np.clip(w - np.hypot(px - t * dx, py - t * dy) + 0.5, 0, 1)
        bt = sample(tex, u, v); bg = sample(grain, u, v); sc = sample(scr, u, v); pt = sample(pits, u, v)
        # skirt: flutes with flat crowns, rounded off at the rim; a step (a brass ledge) up to the bone
        ts = np.clip((R - r) / (0.06 * R), 0, 1)
        fl = np.clip(np.cos(th * flutes) * 2.2, -1, 1)
        hs = 0.28 * R * (0.5 + 0.5 * ts) + 0.045 * R * fl * (r > 0.87 * R) * ts
        notch = np.clip(1 - np.abs(u) / (0.045 * R + 0.06 * (-v - rs)), 0, 1) * (v < -rs) * (r <= R)
        hs = hs - 0.10 * R * notch
        ledge = 0.36 * R - 0.03 * R * np.clip((r - rb) / (rs - rb), 0, 1)
        # the bone top: a ring with a chamfered rim, a wall down to a slightly dished centre
        ring = 0.54 * R - 0.08 * R * np.clip((r - 0.73 * R) / (rb - 0.73 * R), 0, 1) ** 1.6
        wall = np.clip((r - rr_) / (0.035 * R), 0, 1)
        dish = 0.45 * R - 0.025 * R * (1 - np.clip(r / rr_, 0, 1) ** 2)
        top = dish * (1 - wall) + ring * wall
        h = np.where(r <= rb, top, np.where(r <= rs, ledge, np.where(r <= R, hs, 0.0)))
        # the rune, carved into the dish
        box = 0.56 * R; lw = max(1.3, 0.045 * R)
        rn = np.max([seg((a[0] - 0.5) * box * 0.8, (a[1] - 0.5) * box, (b[0] - 0.5) * box * 0.8, (b[1] - 0.5) * box, lw) for a, b in strokes], axis=0)
        rn *= (r < rr_ - 0.03 * R)
        h = h - 0.05 * R * S.blur(rn, 0.6)
        # the pointer: a red enamel line across the ring, the same on every knob
        pw = max(2.2, 0.075 * R)
        pnt = seg(0, -(rr_ + 0.02 * R), 0, -(rb - 0.015 * R), pw)
        h = h - 0.025 * R * S.blur(pnt, 0.5)
        h = h + np.where(r <= rb, 0.35 * bg + 0.5 * bt - 0.6 * pt, 0.25 * bg - 0.35 * pt) - 0.4 * sc * (r <= R)
        # colour: bone, yellowed toward the rim and dirty in the recess; brass dark in the flutes, bright where worn
        q = np.clip(r / rb, 0, 1)
        bonec = BONE[None, None] * np.clip(0.88 + 0.25 * bt, 0.6, 1.2)[..., None]
        yell = np.clip((q - 0.5) * 1.5, 0, 1)
        bonec = bonec * (1 - 0.25 * yell)[..., None] + np.array([0.40, 0.28, 0.12])[None, None] * 0.25 * yell[..., None]
        grime = np.clip(1 - np.abs(r - rr_ * 0.92) / (0.10 * R), 0, 1) * (r < rr_) + 0.5 * pt
        bonec = bonec * (1 - 0.45 * np.clip(grime, 0, 1))[..., None]
        rimwear = np.clip((r - 0.74 * R) / (0.05 * R), 0, 1) * (r <= rb) * np.clip(0.6 + 0.8 * bt, 0, 1)
        bonec = bonec + np.array([0.10, 0.09, 0.07])[None, None] * rimwear[..., None]
        bonec = bonec * (1 - 0.25 * sc * (r <= rb))[..., None]
        ridge = np.clip(fl, 0, 1) * (r > 0.87 * R)
        bw = np.clip(ridge * 0.9 + np.clip((r - 0.95 * R) / (0.04 * R), 0, 1) * 0.6 + (np.abs(r - rs) < 0.012 * R) * 0.7, 0, 1) * np.clip(0.5 + bt, 0, 1)
        brass = BRASS[None, None] * np.clip(0.7 + 0.35 * bt, 0.4, 1.2)[..., None]
        brass = brass * (1 - 0.45 * np.clip(-fl, 0, 1) * (r > 0.87 * R))[..., None]       # dirt in the flutes
        brass = brass * (1 - bw[..., None]) + np.array([0.58, 0.42, 0.17])[None, None] * bw[..., None]
        brass = brass + np.array([0.25, 0.20, 0.12])[None, None] * (sc * (r > rb))[..., None]
        alb = np.where((r <= rb)[..., None], bonec, brass)
        alb = alb * (1 - rn[..., None]) + INK[None, None] * rn[..., None]
        alb = alb * (1 - pnt[..., None] * (r <= rb)[..., None]) + ENAMEL[None, None] * (pnt * (r <= rb))[..., None]
        spec = np.where(r <= rb, 0.26 + 0.5 * pnt, 0.75 + 0.35 * bw); shin = np.where(r <= rb, 14.0 + 30 * pnt, 30.0 + 20 * bw)
        h = S.blur(h, 0.5)
        a = np.clip(R - r + 0.5, 0, 1)
        col = S.light(h, alb, spec, shin, shadow=S.cast_shadow(h, reach=0.8 * R) * (r <= R))
        strip.append(np.dstack([col, a]))
    return np.concatenate(strip, axis=0), n

def lever_frames(angles=(-48, 0, 48)):
    """The chicken-head lever and its shadow on the plate, one frame per voice."""
    f = Z["fv"]
    n = int(240 * f) // 2 * 2; c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    frames = []
    for a in angles:
        ar = np.deg2rad(a)
        m = Image.new("L", (n * 2, n * 2), 0); d = ImageDraw.Draw(m)
        pts = [(0, -94), (5, -70), (14, -14), (17, 8), (13, 36), (0, 42), (-13, 36), (-17, 8), (-14, -14), (-5, -70)]
        pts = [(px * f, py * f) for px, py in pts]
        P = [((c + px * np.cos(ar) - py * np.sin(ar)) * 2, (c + px * np.sin(ar) + py * np.cos(ar)) * 2) for px, py in pts]
        d.polygon(P, fill=255)
        mk = S.arr(m.resize((n, n), Image.LANCZOS))
        body = S.blur(mk, 4.0 * f)
        u = (xx - c) * np.cos(ar) + (yy - c) * np.sin(ar); v = -(xx - c) * np.sin(ar) + (yy - c) * np.cos(ar)
        hl = (14 + 16 * np.clip(body * 1.8 - 0.4, 0, 1) + 4 * np.clip(-v / (80 * f), 0, 1)) * f * (mk > 0.02)
        # a fine engraved line down the pointer, to the tip
        hl = hl - 2.0 * f * np.clip(1.6 * f - np.abs(u), 0, 1) * (v < -20 * f) * (v > -86 * f) * (mk > 0.5)
        hole = np.hypot(xx - c, yy - c) < 5 * f
        hl = np.where(hole, hl - 6 * f, hl)
        h = hl
        alb = BRASS[None, None] * np.clip(0.9 + 0.3 * S.fbm(rng, (n, n), (2, 6, 18, 40)), 0.5, 1.3)[..., None]
        line = np.clip(1.6 * f - np.abs(u), 0, 1) * (v < -20 * f) * (v > -86 * f) * (mk > 0.5)
        alb = alb * (1 - line[..., None]) + INK[None, None] * line[..., None]
        sh = S.cast_shadow(h, reach=90 * f)
        col = S.light(h, alb, 0.9, 30, shadow=sh)
        a_l = np.clip(mk * 1.2, 0, 1)
        shadow_a = 0.72 * S.blur(sh, 3.0 * f) * (1 - a_l)
        rgb = col * a_l[..., None]
        alpha = a_l + shadow_a
        frames.append(np.dstack([np.where(alpha[..., None] > 0, rgb / np.maximum(alpha, 1e-6)[..., None], 0), alpha]))
    return np.concatenate(frames, axis=0), n

def toggle_frames():
    f = Z["ft"]
    n = int(120 * f) // 2 * 2; c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    out = []
    for up in (True, False):
        sgn = -1 if up else 1
        t = np.clip(sgn * (yy - c) / (44 * f), -0.2, 1.0)
        wd = (5 + 3.5 * np.clip(t, 0, 1)) * f
        along = (t >= -0.1) & (t <= 1.0)
        bat = along & (np.abs(xx - c) < wd)
        ball = np.hypot(xx - c, yy - (c + sgn * 44 * f)) < 9 * f
        m = (bat | ball).astype(float)
        across = np.sqrt(np.clip(1 - ((xx - c) / np.maximum(wd, 1)) ** 2, 0, 1))
        h = np.where(bat, (12 + 20 * np.clip(t, 0, 1) + 3 * across) * f, 0)
        db = np.hypot(xx - c, yy - (c + sgn * 44 * f))
        h = np.where(ball, np.maximum(h, (32 + 8 * np.sqrt(np.clip(1 - (db / (9 * f)) ** 2, 0, 1))) * f), h)
        h = S.blur(h, 0.7) * (S.blur(m, 0.7) > 0.05)
        alb = np.ones((n, n, 3)) * BRASS * 1.1
        sh = S.cast_shadow(h, reach=70 * f)
        col = S.light(h, alb, 0.95, 36, shadow=sh)
        a_l = np.clip(S.blur(m, 0.6) * 1.3, 0, 1)
        shadow_a = 0.7 * S.blur(sh, 2.5 * f) * (1 - a_l)
        alpha = a_l + shadow_a
        out.append(np.dstack([np.where(alpha[..., None] > 0, col * a_l[..., None] / np.maximum(alpha, 1e-6)[..., None], 0), alpha]))
    return np.concatenate(out, axis=0), n

def button_frames():
    f = Z["fb"]
    n = int(80 * f) // 2 * 2; c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    r = np.hypot(xx - c, yy - c)
    out = []
    for top in (14.0, 7.0):
        h = np.where(r < 20 * f, (top + 5 * np.sqrt(np.clip(1 - (r / (20 * f)) ** 2, 0, 1))) * f, 0)
        h = np.where((r < 20 * f) & (r > 17 * f), h - 1.5 * f, h)
        alb = BRASS[None, None] * np.clip(0.9 + 0.3 * S.fbm(rng, (n, n), (2, 5, 12, 25)), 0.5, 1.3)[..., None]
        sh = S.cast_shadow(h, reach=40 * f)
        col = S.light(S.blur(h, 0.6), alb, 0.9, 30, shadow=sh)
        a_l = np.clip(20 * f - r + 0.5, 0, 1)
        shadow_a = 0.7 * S.blur(sh, 2.0 * f) * (1 - a_l) * (r < 34 * f)
        alpha = a_l + shadow_a
        out.append(np.dstack([np.where(alpha[..., None] > 0, col * a_l[..., None] / np.maximum(alpha, 1e-6)[..., None], 0), alpha]))
    return np.concatenate(out, axis=0), n

def needle():
    """The needle pointing up, its pivot at (n/2, pivot); a shadow of it; the pivot cap; the glass."""
    fr = L["meter"]["r"] * 0.80
    f = Z["fm"]
    w, hgt_ = int(40 * f) // 2 * 2, int(fr * 1.05 + 40 * f)
    pv = hgt_ - int(30 * f)
    yy, xx = np.mgrid[0:hgt_, 0:w] + 0.5
    length = fr * 0.90
    t = np.clip((pv - yy) / length, -0.25, 1)
    wd = np.where(t >= 0, (2.6 * (1 - t) + 0.7) * f, 3.0 * f)
    m = ((np.abs(xx - w / 2) < wd) & (t > -0.22) & (t < 1)).astype(float)
    m = S.blur(m, 0.6)
    h = (6 + 1.5 * np.sqrt(np.clip(1 - ((xx - w / 2) / np.maximum(wd, 0.5)) ** 2, 0, 1))) * f
    alb = np.ones((hgt_, w, 3)) * np.array([0.035, 0.03, 0.04])
    alb = np.where((t > 0.55)[..., None], np.array([0.30, 0.012, 0.01])[None, None], alb)   # a red tip
    col = S.light(h * (m > 0.05), alb, 0.8, 40, shadow=np.zeros_like(h))
    nd = np.dstack([col, np.clip(m * 1.4, 0, 1)])
    shd = np.dstack([np.zeros((hgt_, w, 3)), 0.55 * S.blur(m, 2.2 * f)])
    # pivot cap
    n = int(60 * f) // 2 * 2; c = n / 2
    py, px = np.mgrid[0:n, 0:n] + 0.5
    r = np.hypot(px - c, py - c)
    hc = np.where(r < 13 * f, (10 + 6 * np.sqrt(np.clip(1 - (r / (13 * f)) ** 2, 0, 1))) * f, 0)
    alb = BRASS[None, None] * np.ones((n, n, 1))
    sh = S.cast_shadow(hc, reach=30 * f)
    colc = S.light(S.blur(hc, 0.5), alb, 0.9, 30, shadow=sh)
    a_l = np.clip(13 * f - r + 0.5, 0, 1)
    sa = 0.6 * S.blur(sh, 2 * f) * (1 - a_l)
    al = a_l + sa
    cap = np.dstack([np.where(al[..., None] > 0, colc * a_l[..., None] / np.maximum(al, 1e-6)[..., None], 0), al])
    # glass: a soft window reflection from the top-left, and a faint rim
    gn = int(2 * fr + 8 * f) // 2 * 2 if WIDE else int(2 * fr + 8); gc = gn / 2
    gy, gx = np.mgrid[0:gn, 0:gn] + 0.5
    gr = np.hypot(gx - gc, gy - gc)
    inside = np.clip(fr - gr + 0.5, 0, 1)
    refl = np.clip(1 - np.hypot(gx - gc * 0.62, gy - gc * 0.55) / (fr * 0.75), 0, 1) ** 2.2
    crescent = refl * np.clip((np.hypot(gx - gc * 1.15, gy - gc * 1.2) - fr * 0.78) / (10 * f), 0, 1)
    rim = np.clip(1 - np.abs(gr - fr + 3 * f) / (3 * f), 0, 1) * 0.25
    ga = np.clip((0.22 * crescent + rim + 0.03) * inside, 0, 1)
    glass = np.dstack([np.ones((gn, gn, 3)) * np.array([0.95, 0.93, 0.88]), ga])
    return nd, shd, cap, glass, pv

def flame():
    f = Z["ff"]
    w, h = int(64 * f) // 2 * 2, int(120 * f) // 2 * 2
    yy, xx = np.mgrid[0:h, 0:w] + 0.5
    cx, base = w / 2, h - 18 * f
    t = np.clip((base - yy) / (92 * f), 0, 1)
    wd = 13 * f * np.sin(np.pi * np.clip(t * 0.9 + 0.08, 0, 1)) ** 0.8 * (1 - 0.5 * t)
    inside = np.clip(1 - np.abs(xx - cx) / np.maximum(wd, 0.5), 0, 1) * (yy < base + 10 * f) * (t < 1)
    bottom = np.clip((yy - (base - 8 * f)) / (14 * f), 0, 1)
    core = np.clip(1 - np.hypot((xx - cx) / (5 * f), (yy - base + 26 * f) / (16 * f)), 0, 1)
    col = np.dstack([np.ones((h, w)), 0.55 + 0.4 * core, 0.12 + 0.6 * core])
    col = col * (1 - bottom[..., None]) + np.array([0.15, 0.25, 0.9])[None, None] * bottom[..., None] * 0.8
    a = np.clip(S.blur(inside, 1.5 * f) * 1.4, 0, 1) * (1 - 0.5 * bottom)
    wick = (np.abs(xx - cx) < 1.6 * f) & (yy > base - 6 * f) & (yy < base + 6 * f)
    col = np.where(wick[..., None], np.array([0.02, 0.015, 0.01])[None, None], col); a = np.maximum(a, wick * 1.0)
    return np.dstack([col, a])

def lamp_lit():
    n = 64; c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    r = np.hypot(xx - c, yy - c)
    dome = np.clip(11 - r + 0.5, 0, 1)
    hot = np.clip(1 - np.hypot(xx - c + 3, yy - c + 3) / 9, 0, 1)
    col = np.dstack([np.ones((n, n)), 0.10 + 0.6 * hot ** 2, 0.06 + 0.4 * hot ** 3])
    glow = 0.45 * np.exp(-(r / 14) ** 2) * (1 - dome)
    return np.dstack([col, np.clip(dome * (0.85 + 0.15 * hot) + glow, 0, 1)])

def eye_glow(eye):
    g = S.blur(eye, 6) * 1.6 + eye * 0.5
    a = np.clip(g, 0, 1)
    return np.dstack([np.ones_like(a), np.full_like(a, 0.28), np.full_like(a, 0.06), a])

if __name__ == "__main__":
    plate, eye, gsoot, caps = panel()
    S.save(f"{OUT}/plate.png", plate)
    S.save(f"{OUT}/soot.png", np.dstack([np.zeros(gsoot.shape + (3,)) + 0.004, gsoot * 0.85]))
    S.save(f"{OUT}/eye_glow.png", eye_glow(eye))
    strips = {}
    for kb in L["knobs"]:
        st, n = knob_strip(kb["R"], kb["id"])
        st[..., :3] *= S.pool(W, H)[int(kb["y"]), int(kb["x"])]
        S.save(f"{OUT}/knob_{kb['id']}.png", st); strips["knob_" + kb["id"]] = n
    P = S.pool(W, H)
    def dim(a, key): a[..., :3] *= P[int(L[key]["y"]), int(L[key]["x"])]; return a
    lv, ln = lever_frames(); S.save(f"{OUT}/lever.png", dim(lv, "voice"))
    tg, tn = toggle_frames(); S.save(f"{OUT}/toggle.png", dim(tg, "toggle"))
    bt, bn = button_frames(); S.save(f"{OUT}/button.png", dim(bt, "button"))
    nd, shd, cap, glass, pv = needle()
    pm = P[int(L["meter"]["y"]), int(L["meter"]["x"])]; nd[..., :3] *= pm; cap[..., :3] *= pm
    S.save(f"{OUT}/needle.png", nd); S.save(f"{OUT}/needle_shadow.png", shd); S.save(f"{OUT}/pivot.png", cap); S.save(f"{OUT}/glass.png", glass)
    S.save(f"{OUT}/flame.png", flame()); S.save(f"{OUT}/lamp.png", lamp_lit())
    lay = dict(scale=K, bay=[BAY_W, 500], layout=L, strips=strips, lever=ln, toggle=tn, button=bn, needle_pivot=pv)
    json.dump(lay, open(f"{OUT}/layout.json", "w"), indent=1, default=float)
    print("done")
