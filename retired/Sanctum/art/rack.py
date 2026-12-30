"""Sanctum's other 21 faceplates, each from a maker of its own, and the shared parts they use, under the one warm light
from the top-left. Writes the images into Assets/ and the layout the editor reads into Source/SanctumArt.h.

Run: python3 -I rack.py [only-these-modules...]     (a full run takes a few minutes)
Flagellant has its own script (flagellant.py); this one copies its layers in and adds its layout.
"""
import sys, os, json, shutil
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sart as S, parts as P, sigils as G

ASSETS = os.path.join(HERE, "..", "Assets")
HEADER = os.path.join(HERE, "..", "Source", "SanctumArt.h")
FLAG = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else None
ONLY = [a for a in sys.argv[1:] if not os.path.isdir(a)]
K = 4
W, H = 219 * K, 500 * K   # the wide bay (the 21 cards are drawn in Blender now; this draws the empty bay's plate)
CX = W / 2
RAIL = np.array([0.010, 0.009, 0.009])   # what shows at the plate's rounded corners

# ---- parameters (from params.txt, made by the param dump) ----
PARAMS = {}
for line in open(os.path.join(HERE, "params.txt")):
    f = line.rstrip("\n").split("|")
    idx, pid = f[0].split(" ")
    choices = [c for c in f[5].split(",") if c] if len(f) > 5 else []
    PARAMS[pid] = dict(index=int(idx), kind=int(f[2][1:]), choices=choices)

# ---- materials ----
def material(kind, col, rng, extra=None):
    col = np.array(col)
    lum = float(col @ [0.3, 0.55, 0.15])
    col = col * (0.60 if lum > 0.25 else 0.72 if lum > 0.08 else 0.92)   # old and dim, like the rest of the chapel
    yy, xx = np.mgrid[0:H, 0:W]
    var = S.fbm(rng, (H, W), (4, 16, 50, 140))
    g = S.blur(rng.r.randn(H, W), 0.7)
    if kind == "enamel":
        h = 0.5 * S.fbm(rng, (H, W), (2, 5, 12, 30)) + 0.12 * g
        alb = col * (1 + 0.10 * var)[..., None]; spec, shin = 0.30, 40.0
    elif kind == "hammer":
        h = 2.6 * S.fbm(rng, (H, W), (4, 8, 14, 30), (0.2, 0.4, 0.3, 0.1)) + 0.15 * g
        alb = col * (1 + 0.18 * var + 0.12 * S.fbm(rng, (H, W), (1, 2, 4, 8)))[..., None]; spec, shin = 0.45, 22.0
    elif kind == "brushed":
        br = S.blur(rng.r.randn(H, W), 40, 0.5)
        h = 0.35 * br / (br.std() + 1e-9) + 0.1 * g
        alb = col * (1 + 0.08 * var + 0.035 * br / (br.std() + 1e-9))[..., None]; spec, shin = 0.6, 28.0
    elif kind == "anodised":
        br = S.blur(rng.r.randn(H, W), 30, 0.4)
        h = 0.2 * br / (br.std() + 1e-9) + 0.08 * g
        alb = col * (1 + 0.08 * var)[..., None]; spec, shin = 0.45, 30.0
    elif kind == "gloss":
        h = 0.10 * S.fbm(rng, (H, W), (3, 9, 27, 60)) + 0.03 * g
        alb = col * (1 + 0.05 * var)[..., None]; spec, shin = 0.85, 90.0
    elif kind == "wood":
        warp = S.fbm(rng, (H, W), (20, 60, 150, 300)) * 30
        rings = np.sin((xx + warp) * 0.11 + 3 * S.fbm(rng, (H, W), (8, 20, 40, 80)))
        fine = S.blur(rng.r.randn(H, W), 0.6, 18)
        alb = col * (0.70 + 0.22 * rings + 0.10 * fine / (fine.std() + 1e-9) + 0.1 * var)[..., None]
        h = 0.4 * rings + 0.3 * fine / (fine.std() + 1e-9); spec, shin = 0.40, 55.0
    elif kind == "stone":
        h = 3.5 * S.fbm(rng, (H, W), (2, 6, 18, 60)) + 0.4 * g
        pits = (S.blur(rng.r.randn(H, W), 1.5) > 0.6).astype(float); h -= 2.0 * S.blur(pits, 1)
        alb = col * (1 + 0.28 * var + 0.12 * S.fbm(rng, (H, W), (1, 3, 9, 20)))[..., None]; spec, shin = 0.04, 8.0
    elif kind == "rust":
        h = 2.0 * S.fbm(rng, (H, W), (1.5, 5, 16, 60)) + 0.5 * g
        pits = (S.blur(rng.r.randn(H, W), 1.2) > 0.5).astype(float); h -= 1.8 * S.blur(pits, 1)
        rust = np.clip(S.fbm(rng, (H, W), (10, 30, 90, 200)) * 1.8 + 0.15, 0, 1)
        alb = (np.array([0.028, 0.026, 0.024]) * (1 - rust[..., None]) + col * rust[..., None]) * (1 + 0.35 * var)[..., None]
        spec, shin = 0.10, 14.0
    elif kind == "verdigris":
        h = 1.2 * S.fbm(rng, (H, W), (2, 6, 20, 60)) + 0.25 * g
        pat = np.clip(S.fbm(rng, (H, W), (3, 10, 30, 80)) * 2.6 - 0.1, 0, 1) ** 1.5
        alb = (col * (1 - pat[..., None]) + np.array([0.06, 0.14, 0.10]) * pat[..., None]) * (1 + 0.25 * var)[..., None]
        spec, shin = 0.35, 22.0
    elif kind == "slate":
        h = 0.9 * S.fbm(rng, (H, W), (1, 3, 9, 30)) + 0.3 * S.blur(rng.r.randn(H, W), 8, 0.6)
        alb = col * (1 + 0.15 * var)[..., None]; spec, shin = 0.08, 10.0
    elif kind == "blacksteel":
        h = 0.6 * S.fbm(rng, (H, W), (1.5, 5, 16, 50)) + 0.2 * g
        alb = col * (1 + 0.25 * var)[..., None]; spec, shin = 0.40, 26.0
    else:
        raise ValueError(kind)
    spec = np.full((H, W), spec); shin = np.full((H, W), shin)
    if kind in ("brushed", "anodised", "blacksteel", "gloss", "verdigris", "hammer"):
        spec = spec * (1 + 0.2 * var)
    return h, alb, spec, shin

# ---- the panel ----
class Plate:
    def __init__(self, spec, rng):
        self.s, self.rng = spec, rng
        self.h, self.alb, self.spec, self.shin = material(spec["mat"], spec["col"], rng)
        z = lambda: np.zeros((H, W))
        self.ink, self.inlay, self.metal, self.mh, self.caps, self.glass, self.face = z(), z(), z(), z(), z(), z(), z()
        self.faceink = z(); self.facecol = np.zeros((H, W, 3)); self.glasscol = np.zeros((H, W, 3)); self.lampglass = z()
        self.metalcol = np.zeros((H, W, 3)); self.metalspec = z()
        self.yy, self.xx = np.mgrid[0:H, 0:W]
        self.ctlsoot = np.zeros((H, W))

    def text(self, s, x, y, size, kind="ink", font=None, spacing=1.0):
        m = S.text(W, H, s, x, y, size, font or self.s.get("font", "IMFellEnglishSC.ttf"), spacing=spacing)
        if kind == "inlay": self.inlay = np.maximum(self.inlay, m)
        else: self.ink = np.maximum(self.ink, m)

    def lines(self, segs, w, kind="ink"):
        m = S.lines(W, H, segs, w)
        if kind == "inlay": self.inlay = np.maximum(self.inlay, m)
        else: self.ink = np.maximum(self.ink, m)

    def metal_part(self, mask, height, col, spec=0.85):
        m = mask > 0.5
        self.mh = np.where(m, height, self.mh); self.metal = np.maximum(self.metal, m.astype(float))
        self.metalcol = np.where(m[..., None], np.array(col)[None, None] * np.ones((H, W, 1)), self.metalcol)
        self.metalspec = np.where(m, spec, self.metalspec)

    def ticks(self, x, y, r0, r1, angles, w=2, kind=None):
        segs = [((x + r0 * np.sin(np.deg2rad(a)), y - r0 * np.cos(np.deg2rad(a))), (x + r1 * np.sin(np.deg2rad(a)), y - r1 * np.cos(np.deg2rad(a)))) for a in angles]
        self.lines(segs, w, kind or self.s.get("tickkind", "ink"))

    # controls
    def knob(self, c):
        R = P.SIZES[c["size"]]; x, y = c["x"], c["y"]
        style = self.s.get("collar", "ticks")
        kind = self.s.get("tickkind", "ink")
        if c["type"] == "sel":
            n = len(c["choices"]); angs = c["angles"]
            self.ticks(x, y, R + 6, R + 16, angs, 3, kind)
            fs = 24 if R < 40 else 26
            sf = self.s.get("smallfont", "SpectralMedium.ttf")
            if max(len(q) for q in c["choices"]) > 5: fs -= 3
            dd = ImageDraw.Draw(S.canvas(4, 4))
            for a, lab in zip(angs, c["choices"]):
                sa, ca = np.sin(np.deg2rad(a)), np.cos(np.deg2rad(a))
                tw = dd.textlength(lab, font=S.font(sf, fs))
                rr = R + 26
                # anchor the label's near edge to the tick, so long names grow away from the knob
                self.text(lab, x + rr * sa + 0.5 * tw * sa, y - rr * ca - 0.45 * fs * ca, fs, kind, sf, 0.0)
        else:
            n = 11 if R > 40 else 9
            angs = np.linspace(-135, 135, n)
            if style == "dots":
                for a in angs:
                    rr = R + 12; m = S.disc(W, H, x + rr * np.sin(np.deg2rad(a)), y - rr * np.cos(np.deg2rad(a)), 3.2)
                    if kind == "inlay": self.inlay = np.maximum(self.inlay, m)
                    else: self.ink = np.maximum(self.ink, m)
            else:
                self.ticks(x, y, R + 6, R + (16 if style == "ticks" else 10), angs, 2, kind)
                self.ticks(x, y, R + 6, R + 22, [angs[0], angs[-1], 0] if c.get("centre") else [angs[0], angs[-1]], 3, kind)
            if style == "ring":   # a raised metal washer under the knob
                d = np.hypot(self.xx - x, self.yy - y)
                mk = (d < R + 4) & (d > R - 2)
                self.metal_part(mk, 2.5 + 1.5 * np.sin(np.pi * np.clip((d - R + 2) / 6, 0, 1)), self.s.get("metal", (0.4, 0.4, 0.4)))
        d = np.hypot(self.xx - x, self.yy - y)
        self.ctlsoot = np.maximum(self.ctlsoot, np.clip(1 - np.abs(d - R - 4) / 10, 0, 1) * 0.6)
        fam = c["fam"]
        top = 0.62 * R if P.FAM[fam]["shape"] != "chicken" else 0.6 * R
        if P.FAM[fam]["shape"] != "chicken":
            self.caps = np.maximum(self.caps, np.where(d < R, top * np.sqrt(np.clip(1 - (d / R) ** 6, 0, 1)), 0))
        else:
            self.caps = np.maximum(self.caps, np.where(d < 0.45 * R, top, 0))
        ly = y + R + (40 if c["type"] == "knob" else 58) if not c.get("above") else y - R - 36
        if c.get("label"): self.text(c["label"], x, ly, 26 if R > 40 else 23, self.s.get("labelkind", kind), None, 1.2)

    def toggle(self, c):
        x, y = c["x"], c["y"]
        d = np.hypot(self.xx - x, self.yy - y)
        hexn = np.maximum.reduce([np.abs((self.xx - x) * np.cos(a) + (self.yy - y) * np.sin(a)) for a in np.deg2rad([0, 60, 120])]) < 15
        plate = self.s.get("toggleplate", "round")
        if plate == "square":
            sq = (np.abs(self.xx - x) < 31) & (np.abs(self.yy - y) < 31)
            e = np.minimum(31 - np.abs(self.xx - x), 31 - np.abs(self.yy - y))
            self.metal_part(sq, 3 + 3 * np.clip(e / 6, 0, 1), self.s.get("metal", (0.4, 0.4, 0.4)))
        else:
            self.metal_part(d < 26, 2.0 + 2.0 * np.clip((26 - d) / 6, 0, 1), self.s.get("metal", (0.4, 0.4, 0.4)))
        self.metal_part(hexn, 11.0, self.s.get("metal", (0.4, 0.4, 0.4)))
        self.metal_part(d < 8, 6.0, self.s.get("metal", (0.4, 0.4, 0.4)))
        kind = self.s.get("labelkind", self.s.get("tickkind", "ink"))
        self.text(c.get("label", "IN"), x, y + 62, 24, kind, None, 1.0)
        self.text(c.get("on", "ON"), x, y - 58, 18, kind, self.s.get("smallfont", "SpectralMedium.ttf"), 0.5)

    def button(self, c):
        x, y = c["x"], c["y"]
        d = np.hypot(self.xx - x, self.yy - y)
        self.metal_part((d < 27) & (d > 20), 4 + 2 * np.sin(np.pi * np.clip((d - 20) / 7, 0, 1)), self.s.get("metal", (0.4, 0.4, 0.4)))
        self.h = np.where(d <= 20, self.h - 3, self.h)
        kind = self.s.get("labelkind", self.s.get("tickkind", "ink"))
        self.text(c["label"], x, y + 52, 23, kind, None, 1.0)

    def lamp(self, x, y, r, colour):
        d = np.hypot(self.xx - x, self.yy - y)
        self.metal_part((d < r + 5) & (d >= r), 5.0 + 1.5 * np.sin(np.pi * (d - r) / 5), self.s.get("metal", (0.4, 0.4, 0.4)))
        dome = d < r
        self.h = np.where(dome, 4 + 4 * np.sqrt(np.clip(1 - (d / r) ** 2, 0, 1)), self.h)
        self.lampglass = np.maximum(self.lampglass, dome.astype(float))
        self.glasscol = np.where(dome[..., None], np.array(P.LAMP[colour])[None, None] * 0.06, self.glasscol)

    def needle(self, c):
        x, y, r = c["x"], c["y"], c["r"]
        d = np.hypot(self.xx - x, self.yy - y)
        fr = r * 0.80
        self.h = np.where(d < r + 2, -14.0, self.h)
        bez = (d >= fr) & (d <= r)
        t = np.clip((d - fr) / (r - fr), 0, 1)
        prof = 12 + 8 * np.sin(np.pi * np.clip(t * 1.1, 0, 1))
        self.metal_part(bez, prof + (t > 0.6) * 1.4 * np.cos(np.arctan2(self.xx - x, -(self.yy - y)) * 120), c.get("bezel", self.s.get("metal", (0.4, 0.4, 0.4))))
        face = d < fr
        self.face = np.maximum(self.face, face.astype(float))
        self.facecol = np.where(face[..., None], np.array(c.get("face", (0.56, 0.48, 0.32)))[None, None] * np.ones((H, W, 1)), self.facecol)
        ink = np.zeros((H, W))
        a0, a1 = c["a0"], c["a1"]
        rr = fr * 0.78
        for i, (v, lab) in enumerate(c["marks"]):
            a = np.deg2rad(a0 + (a1 - a0) * v)
            ink = np.maximum(ink, S.lines(W, H, [((x + rr * np.sin(a), y - rr * np.cos(a)), (x + (rr + 12) * np.sin(a), y - (rr + 12) * np.cos(a)))], 3))
            if lab: ink = np.maximum(ink, S.text(W, H, lab, x + (rr - 20) * np.sin(a), y - (rr - 20) * np.cos(a), 17, "SpectralMedium.ttf"))
        segs = []
        for k in range(31):
            a = np.deg2rad(a0 + (a1 - a0) * k / 30)
            segs.append(((x + rr * np.sin(a), y - rr * np.cos(a)), (x + (rr + 6) * np.sin(a), y - (rr + 6) * np.cos(a))))
        ink = np.maximum(ink, S.lines(W, H, segs, 1))
        arc = [(x + (rr + 12) * np.sin(np.deg2rad(a)), y - (rr + 12) * np.cos(np.deg2rad(a))) for a in np.linspace(a0, a1, 80)]
        ink = np.maximum(ink, S.lines(W, H, [tuple(arc)], 2))
        if c.get("red") is not None:   # a red zone at the top of the scale
            arc = [(x + (rr + 9) * np.sin(np.deg2rad(a)), y - (rr + 9) * np.cos(np.deg2rad(a))) for a in np.linspace(a0 + (a1 - a0) * c["red"], a1, 30)]
            self.redzone = np.maximum(getattr(self, "redzone", np.zeros((H, W))), S.lines(W, H, [tuple(arc)], 6) * face)
        ink = np.maximum(ink, S.text(W, H, c["title"], x, y + fr * 0.40, 20, self.s.get("font", "IMFellEnglishSC.ttf"), spacing=1.5))
        self.faceink = np.maximum(self.faceink, ink * face)

    def ladder(self, c):
        for i in range(c["n"]):
            self.lamp(c["x"] + c["dx"] * i, c["y"] + c["dy"] * i, c.get("r", 9), c["colours"][i] if isinstance(c["colours"], list) else c["colours"])

    def screws(self):
        style = self.s.get("screw", "slot"); col = self.s.get("screwcol", self.s.get("metal", (0.4, 0.4, 0.4)))
        for sx, sy in [(46, 46), (W - 46, 46), (46, H - 46), (W - 46, H - 46)]:
            d = np.hypot(self.xx - sx, self.yy - sy)
            hd = d < 17
            if style == "hex":
                hd = np.maximum.reduce([np.abs((self.xx - sx) * np.cos(a) + (self.yy - sy) * np.sin(a)) for a in np.deg2rad([0, 60, 120])]) < 15
                hs = 9 + 0 * d - 4 * (d < 6)
            else:
                hs = 5 + 6 * np.sqrt(np.clip(1 - (d / 17) ** 2, 0, 1))
                a0 = self.rng.r.uniform(0, np.pi)
                u = np.abs((self.xx - sx) * np.cos(a0) + (self.yy - sy) * np.sin(a0)); v = np.abs(-(self.xx - sx) * np.sin(a0) + (self.yy - sy) * np.cos(a0))
                slot = (u < 2.0) if style == "slot" else np.minimum(u, v) < 2.0
                hs = hs - 4 * slot
            self.metal_part(hd, hs, col)
            self.h = np.where((d < 20) & ~hd, self.h - 1.5, self.h)

    def border(self):
        b = self.s.get("border", "lines")
        kind = self.s.get("tickkind", "ink")
        if b in ("lines", "double"):
            m = S.canvas(W, H); d = ImageDraw.Draw(m)
            for ins, wd in ((26, 3), (36, 2)) if b == "double" else ((30, 2),):
                d.rounded_rectangle([ins, ins, W - 1 - ins, H - 1 - ins], radius=10, outline=255, width=wd)
            mm = S.arr(m)
            for sx, sy in [(46, 46), (W - 46, 46), (46, H - 46), (W - 46, H - 46)]: mm *= 1 - S.disc(W, H, sx, sy, 30)
            if kind == "inlay": self.inlay = np.maximum(self.inlay, mm)
            else: self.ink = np.maximum(self.ink, mm)
        elif b == "rivets":
            for y in np.arange(110, H - 100, 64):
                for x in (22, W - 22):
                    dd = np.hypot(self.xx - x, self.yy - y)
                    self.metal_part(dd < 7, 3 + 4 * np.sqrt(np.clip(1 - (dd / 7) ** 2, 0, 1)), self.s.get("screwcol", self.s.get("metal", (0.4, 0.4, 0.4))))
        elif b == "frame":
            e = np.minimum(np.minimum(self.xx, W - 1 - self.xx), np.minimum(self.yy, H - 1 - self.yy))
            self.h = self.h + 4.0 * np.clip((e - 14) / 3, 0, 1) * np.clip((26 - e) / 3, 0, 1)

    def render(self):
        s = self.s
        self.border(); self.screws()
        # the title, and the maker's mark at the foot
        tsize = s.get("tsize", 10)
        dd = ImageDraw.Draw(S.canvas(4, 4)); tf = s.get("tfont", s.get("font", "IMFellEnglishSC.ttf"))
        if tsize == 10:
            while dd.textlength(s["title"], font=S.font(tf, tsize + 2)) + 4 * len(s["title"]) < W - 150 and tsize < 76: tsize += 2
        self.text(s["title"], CX, s.get("ty", 150), tsize, s.get("titlekind", s.get("tickkind", "ink")), tf, 4)
        if s.get("sub"): self.text(s["sub"], CX, s.get("ty", 150) + tsize * 0.5 + 26, 20, s.get("tickkind", "ink"), s.get("smallfont", "SpectralMedium.ttf"), 3)
        if s.get("maker"): self.text(s["maker"], CX, H - 72, 18, s.get("tickkind", "ink"), s.get("smallfont", "SpectralMedium.ttf"), 3)
        if s.get("sigil"):
            k, sx, sy, sz = s["sigil"]
            m, _ = G.sigil_mask(k, W, H, sx, sy, sz, self.rng)
            self.h = G.engrave(self.h, m); self.inlay = np.maximum(self.inlay, m)
        for c in s["controls"]:
            t = c["type"]
            if t in ("knob", "sel"): self.knob(c)
            elif t == "toggle": self.toggle(c)
            elif t == "button": self.button(c)
            elif t == "needle": self.needle(c)
            elif t == "lamp": self.lamp(c["x"], c["y"], c.get("r", 11), c["colour"])
            elif t == "ladder": self.ladder(c)
            elif t == "grid":
                for row in range(c["rows"]):
                    for col in range(c["cols"]):
                        self.lamp(c["x"] + c["dx"] * col, c["y"] + c["dy"] * row, c.get("r", 8), c["colours"][row])
            if c.get("caption"):
                cx_, cy_ = c["caption"][1], c["caption"][2]
                self.text(c["caption"][0], cx_, cy_, 22, s.get("labelkind", s.get("tickkind", "ink")), None, 1.0)
        for extra in s.get("text", []):
            self.text(extra[0], extra[1], extra[2], extra[3], s.get("tickkind", "ink"), extra[4] if len(extra) > 4 else None, 1.0)
        # edge, corners
        xx, yy = self.xx, self.yy
        rc = 24
        qx = np.clip(np.minimum(xx, W - 1 - xx), 0, None); qy = np.clip(np.minimum(yy, H - 1 - yy), 0, None)
        cornerd = np.where((qx < rc) & (qy < rc), rc - np.hypot(rc - qx, rc - qy), np.minimum(qx, qy))
        alpha = np.clip(cornerd - 2 + 0.5, 0, 1); edge = np.clip(cornerd, 0, None)
        h = self.h - 6.0 * np.clip(1 - edge / 9, 0, 1) ** 2
        ink, inlay = np.clip(self.ink, 0, 1) * (self.metal < 0.5) * (self.face < 0.5), np.clip(self.inlay, 0, 1) * (self.metal < 0.5) * (self.face < 0.5)
        if s.get("tickkind") == "engrave":     # cut into the plate, filled dark
            h = h - 1.6 * S.blur(ink, 0.8)
        else:
            h = h + 0.35 * S.blur(ink, 0.5)    # printed paint sits on the surface
        h = h - 1.6 * S.blur(inlay, 1.3) + 1.3 * S.blur(inlay, 0.5)
        h = np.where(self.metal > 0.5, self.mh, h)
        h = np.where(self.face > 0.5, -14 + 0.3 * self.faceink * 0, h)
        h = S.blur(h, 0.6)
        alb = self.alb.copy()
        # wear: lighter edges, grime in the corners
        wear = np.clip(1 - edge / 18, 0, 1) * np.clip(S.fbm(self.rng, (H, W), (2, 6, 20, 40)) + 0.3, 0, 1) * s.get("wear", 0.6)
        alb = alb * (1 + 0.5 * wear)[..., None]
        inkc = np.array(s.get("ink", (0.8, 0.78, 0.7)))
        alb = alb * (1 - ink[..., None]) + inkc[None, None] * ink[..., None]
        gold = np.array(s.get("inlaycol", (0.50, 0.34, 0.12)))
        gv = np.clip(0.75 + 0.5 * S.fbm(self.rng, (H, W), (2, 6, 20, 60)), 0.3, 1.3)
        alb = alb * (1 - inlay[..., None]) + gold[None, None] * gv[..., None] * inlay[..., None]
        mv = np.clip(0.8 + 0.4 * S.fbm(self.rng, (H, W), (3, 10, 30, 90)), 0.35, 1.3)
        mm = (self.metal > 0.5).astype(float)
        alb = alb * (1 - mm[..., None]) + self.metalcol * mv[..., None] * mm[..., None]
        fm = (self.face > 0.5).astype(float)
        fv = np.clip(0.88 + 0.25 * S.fbm(self.rng, (H, W), (6, 20, 60, 120)), 0.5, 1.2)
        alb = alb * (1 - fm[..., None]) + self.facecol * fv[..., None] * fm[..., None]
        fik = np.array(s.get("faceink", (0.03, 0.025, 0.02)))
        alb = np.where((self.faceink > 0.3)[..., None], fik[None, None], alb)
        if hasattr(self, "redzone"): alb = alb * (1 - self.redzone[..., None]) + np.array([0.32, 0.015, 0.01])[None, None] * self.redzone[..., None]
        lg = (self.lampglass > 0.5)
        alb = np.where(lg[..., None], self.glasscol, alb)
        spec = np.where(mm > 0.5, self.metalspec, self.spec) * (1 - fm) + 0.05 * fm
        spec = spec + 0.5 * inlay - 0.5 * self.spec * ink * (s.get("tickkind") != "engrave") + 0.8 * lg
        shin = np.where(mm > 0.5, 32.0, self.shin) + 40 * lg
        shadow = S.cast_shadow(h + self.caps)
        occl = S.ao(h + self.caps)
        col = S.light(h, alb, spec, shin, shadow=shadow, occl=occl)
        soot = np.clip(S.blur(1 - np.clip(edge / 90, 0, 1), 22) * 0.8, 0, 1)
        soot = np.clip(soot + 0.35 * np.clip(S.fbm(self.rng, (H, W), (20, 60, 160, 300)) + 0.1, 0, 1) * np.clip(1 - edge / 260, 0, 1), 0, 1) * s.get("grime", 1.0)
        soot = soot + 0.35 * S.blur(np.clip(self.caps, 0, 1) * 0 + self.ctlsoot, 14)   # handled grime round the controls
        col = col * (1 - 0.48 * np.clip(soot, 0, 1)[..., None])
        col = col * S.pool(W, H, floor=0.40)[..., None]
        col = np.clip(1.18 * col ** 1.14, 0, 1)
        out = col * alpha[..., None] + RAIL[None, None] * (1 - alpha[..., None])
        return out

# ---- layout helpers ----
def angles_for(n, span=None):
    span = span or min(135, 30 * (n - 1))
    return [(-span + 2 * span * k / (n - 1)) if n > 1 else 0 for k in range(n)]

def kn(pid, label, x, y, size, fam=None, **kw): return dict(type="knob", pid=pid, label=label, x=x, y=y, size=size, fam=fam, **kw)
def sel(pid, label, x, y, size, fam=None, span=None, choices=None, **kw):
    ch = choices or PARAMS[pid]["choices"]
    return dict(type="sel", pid=pid, label=label, x=x, y=y, size=size, fam=fam, choices=ch, angles=angles_for(len(ch), span), **kw)
def tog(pid, x, y, label="IN", on="ON", metal=None): return dict(type="toggle", pid=pid, x=x, y=y, label=label, on=on, metal=metal)
def btn(pid, label, x, y, colour, lamp="amber"): return dict(type="button", pid=pid, label=label, x=x, y=y, colour=colour, lamp=lamp)
def needle(x, y, r, src, lo, hi, marks, title, a0=-50, a1=50, curve=0, **kw): return dict(type="needle", x=x, y=y, r=r, src=src, lo=lo, hi=hi, marks=marks, title=title, a0=a0, a1=a1, curve=curve, **kw)
def lamp(x, y, colour, src, lo, hi, r=11, **kw): return dict(type="lamp", x=x, y=y, colour=colour, src=src, lo=lo, hi=hi, r=r, **kw)
def ladder(x, y, dx, dy, n, colours, src, lo, hi, r=9, **kw): return dict(type="ladder", x=x, y=y, dx=dx, dy=dy, n=n, colours=colours, src=src, lo=lo, hi=hi, r=r, **kw)

# a meter's source: ("mod", k) one of the card's own readings, ("lufs",), ("level",) the output level in dB, ("cut",) Absolve's bands
GRDB = [(0, "0"), (0.455, "3"), (0.639, "6"), (0.788, "10"), (1, "20")]   # with curve 1 (log1p), 0..20 dB, as on Flagellant

SPECS = {
 "Veil": dict(id=1, mat="enamel", col=(0.48, 0.41, 0.28), ink=(0.03, 0.025, 0.02), font="CinzelBold.ttf", tickkind="ink", knob="bakelite",
     metal=(0.30, 0.30, 0.29), screw="phillips", border="double", sub="FILTER  .  HAZE", maker="ORDO VELUM  .  NO. 7", wear=0.4, grime=0.8,
     controls=[needle(CX, 440, 130, ("mod", 0), 0, 0.3, [(0, "0"), (0.5, ""), (1, "HOT")], "HEAT", red=0.75, face=(0.60, 0.54, 0.40)),
               kn("vl_hp", "HIGH PASS", 150, 840, "l"), kn("vl_lp", "LOW PASS", W - 150, 840, "l"),
               sel("vl_slope", "SLOPE", CX, 1110, "m", span=60),
               kn("vl_drive", "DRIVE", 150, 1390, "m"), kn("vl_haunt", "HAUNT", W - 150, 1390, "m"),
               lamp(CX, 1390, "violet", ("mod", 1), 0, 0.5, caption=("GHOST", CX, 1440)),
               tog("vl_in", CX, 1700)]),
 "Litany": dict(id=2, mat="enamel", col=(0.13, 0.012, 0.010), ink=(0.62, 0.46, 0.18), font="IMFellEnglishSC.ttf", tickkind="inlay", knob="ivory",
     metal=(0.50, 0.34, 0.12), screw="slot", border="double", sub="FOUR BANDS", maker="CANTOR & SONS", sigil=("hand", CX, 300, 46), wear=0.5,
     controls=[kn("eq_hg", "HIGH", 190, 500, "m"), kn("eq_hf", "", 420, 500, "s"),
               kn("eq_pg", "PRESENCE", 190, 770, "m"), kn("eq_pf", "", 420, 770, "s"),
               kn("eq_bg", "BODY", 190, 1040, "m"), kn("eq_bf", "", 420, 1040, "s"),
               kn("eq_lg", "LOW", 190, 1310, "m", centre=True), kn("eq_lf", "", 420, 1310, "s"),
               sel("eq_shape", "SHAPE", 150, 1560, "s", span=40), kn("eq_swing", "SWING", W - 150, 1560, "s"),
               lamp(CX, 1560, "amber", ("mod", 0), 0, 1, r=9),
               tog("eq_in", CX, 1760)]),
 "Hush": dict(id=3, mat="anodised", col=(0.020, 0.020, 0.022), ink=(0.70, 0.70, 0.68), font="SpectralMedium.ttf", tfont="CinzelBold.ttf", tickkind="ink", knob="alu",
     metal=(0.45, 0.45, 0.45), screw="hex", screwcol=(0.05, 0.05, 0.05), border="lines", sub="DE-ESS", maker="SILENTIUM INSTRUMENTS", wear=0.3,
     controls=[ladder(CX, 330, 0, 44, 10, ["red", "red", "amber", "amber", "amber", "amber", "green", "green", "green", "green"], ("mod", 0), 0, 12, r=10, invert=True, caption=("CUT", CX, 790)),
               kn("hs_freq", "FREQ", 150, 980, "l"), kn("hs_amt", "AMOUNT", W - 150, 980, "l"),
               kn("hs_mercy", "MERCY", CX, 1250, "m"),
               btn("hs_auto", "AUTO", 150, 1500, "black", "green"), btn("hs_listen", "LISTEN", W - 150, 1500, "black", "amber"),
               tog("hs_in", CX, 1740)]),
 "Binding": dict(id=4, mat="hammer", col=(0.035, 0.075, 0.045), ink=(0.75, 0.74, 0.66), font="CinzelBold.ttf", tickkind="ink", knob="bakelite",
     metal=(0.42, 0.42, 0.40), screw="phillips", border="lines", sub="COMPRESSOR", maker="VINCULUM WORKS", wear=0.6,
     controls=[needle(CX, 430, 130, ("mod", 0), 0, 20, GRDB, "GR", curve=1, face=(0.55, 0.50, 0.38)),
               sel("cp_char", "CHARACTER", CX, 760, "m", span=60, fam="chicken"),
               kn("cp_thr", "THRESHOLD", 150, 1010, "m"), kn("cp_ratio", "RATIO", W - 150, 1010, "m"),
               kn("cp_att", "ATTACK", 116, 1260, "s"), kn("cp_rel", "RELEASE", CX, 1260, "s"), kn("cp_make", "MAKEUP", W - 116, 1260, "s"),
               kn("cp_tremble", "TREMBLE", CX, 1470, "s"),
               tog("cp_auto", 120, 1700, "AUTO"), tog("cp_schp", CX, 1700, "SC HP"), tog("cp_in", W - 120, 1700)]),
 "Brand": dict(id=5, mat="brushed", col=(0.34, 0.14, 0.065), ink=(0.010, 0.005, 0.003), font="IMFellEnglishSC.ttf", tickkind="engrave", knob="chicken",
     metal=(0.48, 0.30, 0.12), screw="slot", border="rivets", screwcol=(0.40, 0.22, 0.10), sub="SATURATION", maker="FORGE OF THE ACOLYTE", sigil=("crown", CX, 300, 44), wear=0.7,
     controls=[sel("br_type", "TYPE", CX, 590, "l", span=110),
               kn("br_drive", "DRIVE", CX, 930, "l"),
               kn("br_tone", "TONE", 150, 1200, "m", centre=True), kn("br_mix", "MIX", W - 150, 1200, "m"),
               kn("br_hunger", "HUNGER", CX, 1410, "s"),
               lamp(110, 1400, "red", ("mod", 0), 0, 0.3, caption=("HEAT", 110, 1450)), lamp(W - 110, 1400, "amber", ("mod", 1), 0, 1, caption=("FED", W - 110, 1450)),
               tog("br_auto", 150, 1710, "AUTO GAIN"), tog("br_in", W - 150, 1710)]),
 "Undertow": dict(id=6, mat="enamel", col=(0.012, 0.025, 0.075), ink=(0.70, 0.72, 0.78), font="SpectralMedium.ttf", tfont="CinzelBold.ttf", tickkind="ink", knob="alu",
     metal=(0.45, 0.45, 0.46), screw="hex", screwcol=(0.40, 0.40, 0.42), border="lines", collar="dots", sub="LOW END", maker="ABYSSAL ACOUSTICS", wear=0.4,
     controls=[needle(CX, 440, 130, ("mod", 0), -12, 12, [(0, "-12"), (0.25, "-6"), (0.5, "0"), (0.75, "+6"), (1, "+12")], "LOWS dB", face=(0.50, 0.52, 0.55)),
               kn("un_weight", "WEIGHT", CX, 820, "l", centre=True),
               kn("un_tune", "TUNE", 150, 1100, "m"), kn("un_room", "MAKE ROOM", W - 150, 1100, "m"),
               kn("un_pull", "PULL", CX, 1350, "s"),
               lamp(CX, 1540, "blue", ("mod", 1), 0, 1, caption=("SUB", CX, 1590)),
               tog("un_in", CX, 1740)]),
 "Apse": dict(id=7, mat="wood", col=(0.030, 0.020, 0.014), ink=(0.62, 0.46, 0.18), font="IMFellEnglishSC.ttf", tickkind="inlay", knob="ivory",
     metal=(0.50, 0.34, 0.12), screw="slot", border="double", sub="REVERB", maker="THE SEANCE ROOM", sigil=("candle", CX, 300, 46), wear=0.4,
     controls=[sel("rv_room", "ROOM", CX, 560, "l", span=120, fam="ivory"),
               kn("rv_size", "SIZE", 150, 870, "m"), kn("rv_decay", "DECAY", W - 150, 870, "m"),
               kn("rv_pre", "PRE", 116, 1120, "s"), kn("rv_mix", "MIX", CX, 1120, "s"), kn("rv_seance", "SEANCE", W - 116, 1120, "s"),
               btn("rv_duck", "DUCK", 150, 1360, "brass", "amber"), btn("rv_freeze", "FREEZE", W - 150, 1360, "brass", "blue"),
               ladder(CX - 80, 1530, 40, 0, 5, "amber", ("mod", 0), 0, 1, r=9, caption=("RING", CX, 1580)),
               tog("rv_in", CX, 1740)]),
 "Measure": dict(id=8, mat="brushed", col=(0.42, 0.42, 0.41), ink=(0.03, 0.03, 0.03), font="SpectralMedium.ttf", tfont="CinzelBold.ttf", tickkind="ink", knob="bakelite",
     metal=(0.30, 0.30, 0.30), screw="phillips", border="frame", sub="LOUDNESS", maker="MENSURA LABS", wear=0.3, grime=0.6,
     controls=[needle(CX, 440, 140, ("lufs",), -30, 0, [(0, "-30"), (1 / 3, "-20"), (2 / 3, "-10"), (14 / 15, "-2"), (1, "0")], "LUFS", red=0.85, face=(0.62, 0.60, 0.52)),
               sel("lm_target", "TARGET", CX, 790, "m", span=60),
               kn("lm_gain", "GAIN", 150, 1030, "m"), kn("lm_ceil", "CEILING", W - 150, 1030, "m"),
               kn("lm_rel", "RELEASE", 116, 1280, "s"), kn("lm_look", "LOOK", CX, 1280, "s"), kn("lm_iron", "IRON", W - 116, 1280, "s"),
               lamp(CX, 1500, "red", ("mod", 0), 0, 3, caption=("LIMIT", CX, 1550)),
               tog("lm_tp", 150, 1720, "TRUE PEAK"), tog("lm_in", W - 150, 1720)]),
 "Vigil": dict(id=9, mat="slate", col=(0.030, 0.032, 0.034), ink=(0.62, 0.62, 0.58), font="IMFellEnglishSC.ttf", tickkind="ink", knob="bone",
     metal=(0.30, 0.28, 0.25), screw="slot", screwcol=(0.25, 0.22, 0.18), border="lines", sub="GATE", maker="THE NIGHT WATCH", wear=0.7,
     controls=[lamp(CX, 400, "amber", ("mod", 0), 0, 1, r=24, caption=("OPEN", CX, 470)),
               kn("vg_thr", "THRESHOLD", CX, 760, "l"),
               kn("vg_range", "RANGE", 150, 1060, "m"), kn("vg_rel", "RELEASE", W - 150, 1060, "m"),
               kn("vg_darken", "DARKEN", 150, 1320, "s"), kn("vg_key", "KEY", W - 150, 1320, "s"),
               tog("vg_in", CX, 1700)],
     text=[("WATCH  .  WAIT  .  CLOSE", CX, 1520, 20, "SpectralMedium.ttf")]),
 "Seal": dict(id=10, mat="enamel", col=(0.58, 0.48, 0.32), ink=(0.20, 0.02, 0.015), font="IMFellEnglishSC.ttf", tickkind="ink", knob="oxblood",
     metal=(0.45, 0.30, 0.12), screw="slot", border="double", sub="LIMITER", maker="SIGILLUM & CO.", wear=0.5,
     controls=[needle(CX, 430, 125, ("mod", 0), 0, 20, GRDB, "GR", curve=1, face=(0.62, 0.55, 0.40)),
               kn("se_gain", "GAIN", CX, 800, "l", seal=True),
               kn("se_ceil", "CEILING", 150, 1100, "m"), kn("se_rel", "RELEASE", W - 150, 1100, "m"),
               kn("se_wax", "WAX", CX, 1340, "m"),
               tog("se_in", CX, 1700)]),
 "Strike": dict(id=11, mat="blacksteel", col=(0.018, 0.017, 0.016), ink=(0.70, 0.28, 0.05), font="CinzelBold.ttf", tickkind="ink", knob="bakelite",
     metal=(0.20, 0.20, 0.20), screw="hex", screwcol=(0.08, 0.08, 0.08), border="rivets", sub="TRANSIENTS", maker="ANVIL FOUNDRY", wear=0.7,
     controls=[lamp(CX, 330, "amber", ("mod", 0), 0, 1, r=16),
               needle(CX, 590, 120, ("mod", 1), -12, 12, [(0, "-12"), (0.5, "0"), (1, "+12")], "dB", face=(0.12, 0.11, 0.10), faceink=(0.75, 0.32, 0.06), bezel=(0.18, 0.18, 0.18)),
               kn("st_attack", "ATTACK", 150, 920, "m", centre=True), kn("st_sustain", "SUSTAIN", W - 150, 920, "m", centre=True),
               kn("st_speed", "SPEED", 116, 1180, "s"), kn("st_anvil", "ANVIL", CX, 1180, "s"), kn("st_tune", "TUNE", W - 116, 1180, "s"),
               tog("st_in", CX, 1700)]),
 "Choir": dict(id=12, mat="enamel", col=(0.17, 0.21, 0.27), ink=(0.70, 0.73, 0.78), font="IMFellEnglishSC.ttf", tickkind="ink", knob="ivory",
     metal=(0.40, 0.40, 0.42), screw="phillips", border="lines", sub="CHORUS", maker="CHORUS ANGELORUM", wear=0.4,
     controls=[ladder(CX - 120, 360, 80, 0, 4, "blue", ("mod", 0), 0, 1, r=13, each=True, caption=("VOICES", CX, 420)),
               sel("ch_voices", "", CX, 630, "m", span=60),
               kn("ch_rate", "RATE", 150, 900, "m"), kn("ch_depth", "DEPTH", W - 150, 900, "m"),
               kn("ch_width", "WIDTH", 116, 1160, "s"), kn("ch_age", "AGE", CX, 1160, "s"), kn("ch_mix", "MIX", W - 116, 1160, "s"),
               tog("ch_in", CX, 1700)]),
 "Echoes": dict(id=13, mat="hammer", col=(0.06, 0.075, 0.065), ink=(0.72, 0.72, 0.64), font="SpectralMedium.ttf", tfont="CinzelBold.ttf", tickkind="ink", knob="bakelite",
     metal=(0.42, 0.42, 0.40), screw="phillips", border="lines", sub="TAPE DELAY", maker="RESONANCE OF THE CRYPT", wear=0.6,
     controls=[kn("ec_time", "TIME", CX, 520, "l"),
               kn("ec_fb", "FEEDBACK", 150, 830, "m"), kn("ec_mix", "MIX", W - 150, 830, "m"),
               kn("ec_tone", "TONE", 116, 1090, "s", centre=True), kn("ec_wear", "WEAR", CX, 1090, "s"), kn("ec_scatter", "SCATTER", W - 116, 1090, "s"),
               ladder(CX - 140, 1350, 40, 0, 8, ["green"] * 6 + ["amber", "red"], ("mod", 0), 0, 1, r=9, caption=("REPEATS", CX, 1400)),
               tog("ec_ping", 150, 1700, "PING PONG"), tog("ec_in", W - 150, 1700)]),
 "Gilding": dict(id=14, mat="brushed", col=(0.45, 0.31, 0.10), ink=(0.03, 0.02, 0.01), font="IMFellEnglishSC.ttf", tickkind="engrave", knob="chicken",
     metal=(0.30, 0.22, 0.08), screw="slot", border="frame", sub="PASSIVE EQ", maker="AURUM TONE", wear=0.5,
     controls=[kn("gd_lboost", "LOW BOOST", 150, 470, "m"), kn("gd_latten", "ATTEN", W - 150, 470, "m"),
               sel("gd_lfreq", "CPS", CX, 720, "s", span=60),
               kn("gd_hboost", "HIGH BOOST", 150, 1010, "m"), kn("gd_hatten", "ATTEN", W - 150, 1010, "m"),
               sel("gd_hfreq", "KCS", CX, 1260, "s", span=110),
               lamp(CX, 1490, "amber", ("mod", 0), 0, 0.3, caption=("GLOW", CX, 1540)),
               tog("gd_in", CX, 1720)]),
 "Shackle": dict(id=15, mat="rust", col=(0.11, 0.045, 0.02), ink=(0.66, 0.62, 0.55), font="CinzelBold.ttf", tickkind="ink", knob="skull",
     metal=(0.18, 0.14, 0.11), screw="hex", screwcol=(0.10, 0.08, 0.06), border="rivets", sub="VARI-MU", maker="IRON VOW CO.", wear=0.9, grime=1.3,
     controls=[needle(CX, 430, 130, ("mod", 0), 0, 20, GRDB, "GR", curve=1, face=(0.45, 0.40, 0.30), bezel=(0.20, 0.16, 0.12)),
               kn("sh_squeeze", "SQUEEZE", CX, 790, "l"),
               kn("sh_strain", "STRAIN", 150, 1080, "m"), sel("sh_speed", "SPEED", W - 150, 1080, "s", span=60, fam="bakelite"),
               kn("sh_rattle", "RATTLE", 150, 1340, "s"), kn("sh_mix", "MIX", W - 150, 1340, "s"),
               tog("sh_in", CX, 1700)]),
 "Covenant": dict(id=16, mat="gloss", col=(0.010, 0.010, 0.011), ink=(0.62, 0.46, 0.18), font="CinzelBold.ttf", tickkind="inlay", knob="alu",
     metal=(0.50, 0.34, 0.12), screw="slot", border="double", sub="BUS COMPRESSOR", maker="THE COVENANT", wear=0.3, grime=0.7,
     controls=[needle(CX, 430, 130, ("mod", 0), 0, 20, GRDB, "GR", curve=1, face=(0.08, 0.07, 0.06), faceink=(0.62, 0.46, 0.18)),
               kn("cv_thr", "THRESHOLD", CX, 780, "l"),
               sel("cv_ratio", "RATIO", 116, 1070, "s", span=70), sel("cv_attack", "ATTACK", CX, 1070, "s", span=110), sel("cv_release", "RELEASE", W - 116, 1070, "s", span=90),
               kn("cv_mix", "MIX", 150, 1360, "m"), btn("cv_oath", "OATH", W - 150, 1360, "black", "red"),
               tog("cv_in", CX, 1700)]),
 "Scroll": dict(id=17, mat="wood", col=(0.10, 0.055, 0.030), ink=(0.70, 0.62, 0.45), font="IMFellEnglishSC.ttf", tickkind="ink", knob="ivory",
     metal=(0.50, 0.34, 0.12), screw="slot", border="frame", sub="TAPE", maker="RELIC RECORDING", sigil=("skull", CX, 280, 40), wear=0.5,
     controls=[needle(CX, 520, 120, ("mod", 1), 0, 1, [(0, "-20"), (0.5, "-7"), (0.8, "0"), (1, "+3")], "VU", red=0.8, face=(0.62, 0.52, 0.32)),
               kn("sc_drive", "DRIVE", CX, 860, "l"),
               kn("sc_wow", "WOW", 116, 1120, "s"), kn("sc_flutter", "FLUTTER", CX, 1120, "s"), kn("sc_bump", "BUMP", W - 116, 1120, "s"),
               kn("sc_hiss", "HISS", 150, 1350, "s"), kn("sc_age", "AGE", W - 150, 1350, "s"),
               sel("sc_speed", "IPS", CX, 1490, "s", span=50),
               tog("sc_in", CX, 1745)]),
 "Shear": dict(id=18, mat="enamel", col=(0.20, 0.012, 0.010), ink=(0.85, 0.80, 0.70), font="CinzelBold.ttf", tickkind="ink", knob="bakelite",
     metal=(0.42, 0.42, 0.42), screw="phillips", border="lines", sub="CLIPPER", maker="EDGE OF SHEAR", wear=0.5,
     controls=[lamp(150, 360, "green", ("mod", 0), 0, 1, caption=("IN", 150, 410)), lamp(CX, 360, "red", ("mod", 1), 0, 1, r=13, caption=("CLIP", CX, 410)), lamp(W - 150, 360, "amber", ("mod", 2), 0, 1, caption=("OUT", W - 150, 410)),
               sel("sr_type", "EDGE", CX, 640, "m", span=70),
               kn("sr_input", "INPUT", 150, 930, "l"), kn("sr_ceil", "CEILING", W - 150, 930, "l"),
               kn("sr_output", "OUTPUT", 150, 1240, "m", centre=True), kn("sr_shatter", "SHATTER", W - 150, 1240, "m"),
               tog("sr_in", CX, 1700)]),
 "Wings": dict(id=19, mat="enamel", col=(0.40, 0.355, 0.27), ink=(0.075, 0.045, 0.015), font="IMFellEnglishSC.ttf", tickkind="ink", titlekind="inlay", knob="ivory",
     metal=(0.50, 0.34, 0.12), screw="slot", border="double", sub="STEREO", maker="SERAPHIM", wear=0.3, grime=0.8, inlaycol=(0.30, 0.19, 0.06),
     controls=[needle(CX, 430, 130, ("mod", 0), -1, 1, [(0, "-1"), (0.5, "0"), (1, "+1")], "PHASE", face=(0.70, 0.66, 0.56)),
               kn("wg_width", "WIDTH", CX, 780, "l"),
               kn("wg_bass", "BASS MONO", 150, 1060, "m"), kn("wg_flap", "FLAP", W - 150, 1060, "m"),
               kn("wg_rate", "RATE", CX, 1300, "s"),
               btn("wg_mono", "MONO", 150, 1700, "brass", "amber"), tog("wg_in", W - 150, 1700)]),
 "Absolve": dict(id=20, mat="verdigris", col=(0.24, 0.10, 0.045), ink=(0.70, 0.65, 0.52), font="IMFellEnglishSC.ttf", tickkind="ink", knob="copper",
     metal=(0.40, 0.18, 0.08), screw="slot", border="lines", sub="RESONANCE", maker="ABSOLUTION ENG.", wear=0.6,
     controls=[dict(type="grid", x=CX - 7.5 * 30, y=350, dx=30, dy=30, cols=16, rows=4, colours=["red", "amber", "amber", "green"], r=9, src=("cut",), lo=0, hi=12,
                    caption=("CUT", CX, 500)),
               kn("ab_depth", "DEPTH", CX, 760, "l"),
               kn("ab_speed", "SPEED", 150, 1050, "m"), kn("ab_sharp", "SHARP", W - 150, 1050, "m"),
               sel("ab_focus", "FOCUS", CX, 1320, "m", span=70),
               tog("ab_in", CX, 1720)]),
 "Pilgrim": dict(id=21, mat="stone", col=(0.40, 0.27, 0.13), ink=(0.06, 0.035, 0.02), font="IMFellEnglishSC.ttf", tickkind="engrave", knob="jade",
     metal=(0.40, 0.27, 0.10), screw="slot", border="frame", sub="DISTANCE", maker="THE PILGRIM'S ROAD", wear=0.8, grime=1.1,
     controls=[lamp(CX, 370, "amber", ("mod", 0), 0, 1, r=20, caption=("LANTERN", CX, 430)),
               kn("pg_distance", "DISTANCE", CX, 650, "l"),
               kn("pg_air", "AIR", 150, 960, "m"), kn("pg_wander", "WANDER", W - 150, 960, "m"),
               kn("pg_side", "SIDE", CX, 1220, "m", centre=True),
               tog("pg_in", CX, 1700)]),
}
for name, s in SPECS.items():
    s["title"] = s.get("title", name.upper())
    for c in s["controls"]:
        if c["type"] in ("knob", "sel") and not c.get("fam"): c["fam"] = s["knob"]
        if c["type"] == "toggle" and not c.get("metal"):
            m = s.get("metal", (0.4,) * 3)
            c["metal"] = ("black" if np.mean(m) < 0.15 else "chrome") if m[0] - m[2] < 0.06 else "brass"

# ---- the empty bay: a blanking plate ----
def empty_plate(rng):
    s = dict(mat="hammer", col=(0.016, 0.015, 0.015), ink=(0.40, 0.36, 0.30), font="IMFellEnglishSC.ttf", tickkind="engrave", metal=(0.25, 0.25, 0.25),
             screw="phillips", border="frame", title="EMPTY", controls=[], sub="", maker="", wear=0.5,
             text=[("CHOOSE A CARD", CX, 1000, 40, "SpectralMedium.ttf")])
    p = Plate(s, rng)
    # vent slots
    for y in range(420, 1600, 60):
        if 880 < y < 1120: continue
        sl = (np.abs(p.yy - y) < 10) & (np.abs(p.xx - CX) < 250)
        e = np.minimum(10 - np.abs(p.yy - y), 250 - np.abs(p.xx - CX))
        p.h = np.where(sl, p.h - 8 * np.clip(e / 4, 0, 1), p.h)
    return p.render()

# ---- writing ----
def save_jpg(path, rgb):
    a = S.down(rgb, 2)
    Image.fromarray((S.to_srgb(a) * 255 + 0.5).astype(np.uint8), "RGB").save(path, quality=90, optimize=True)

def cpp_str(s): return '"' + s + '"'

def main():
    os.makedirs(ASSETS, exist_ok=True)
    rng = S.Rng(1313)
    def redesigned(n): return os.path.exists(os.path.join(HERE, "blender", "out", n.lower(), "sanctum.json"))
    names = [n for n in SPECS if (not ONLY or n in ONLY) and not redesigned(n)]
    for n in names:
        print("plate", n, flush=True)
        save_jpg(os.path.join(ASSETS, f"plate_{n.lower()}.jpg"), Plate(SPECS[n], S.Rng(SPECS[n]["id"] * 101)).render())
    if not ONLY or "Empty" in ONLY:
        save_jpg(os.path.join(ASSETS, "plate_empty.jpg"), empty_plate(S.Rng(5)))
    # shared parts
    parts = dict(knob=set(), toggle=set(), button=set(), lamp=set(), needle=set())
    for nm_, s in SPECS.items():
        if redesigned(nm_): continue
        for c in s["controls"]:
            t = c["type"]
            if t in ("knob", "sel"): parts["knob"].add((c["fam"], c["size"], bool(c.get("seal"))))
            elif t == "toggle": parts["toggle"].add(c["metal"])
            elif t == "button": parts["button"].add(c["colour"]); parts["lamp"].add(c["lamp"])
            elif t == "lamp": parts["lamp"].add(c["colour"])
            elif t in ("ladder", "grid"): [parts["lamp"].add(x) for x in (c["colours"] if isinstance(c["colours"], list) else [c["colours"]])]
            elif t == "needle": parts["needle"].add((c["r"], tuple(c.get("faceink", (0.03, 0.025, 0.02)))))
    if not ONLY or "parts" in ONLY:
        prng = S.Rng(77)
        for fam, size, seal in sorted(parts["knob"]):
            print("knob", fam, size, seal, flush=True)
            st, n = P.knob_strip(prng, fam, P.SIZES[size], seal)
            st[..., :3] *= 0.86
            S.save(os.path.join(ASSETS, f"knob_{fam}_{size}{'_seal' if seal else ''}.png"), st)
        for m in sorted(parts["toggle"]):
            st, n = P.toggle_strip(prng, m); st[..., :3] *= 0.86; S.save(os.path.join(ASSETS, f"toggle_{m}.png"), st)
        BCOL = dict(black=(0.02, 0.02, 0.02), brass=(0.42, 0.28, 0.10), red=(0.25, 0.02, 0.015))
        for b in sorted(parts["button"]):
            st, n = P.button_strip(prng, BCOL[b]); st[..., :3] *= 0.86; S.save(os.path.join(ASSETS, f"button_{b}.png"), st)
        for l in sorted(parts["lamp"]):
            S.save(os.path.join(ASSETS, f"lamp_{l}.png"), P.lamp_lit(l, 11))
        for r, ink in sorted(parts["needle"]):
            nm = f"needle_{r}" + ("_light" if ink[0] > 0.3 else "")
            dark = ink[0] <= 0.3
            nd, shd, cap, gl, pv = P.needle_set(prng, r * 0.80, colr=(0.035, 0.03, 0.04) if dark else (0.70, 0.55, 0.25))
            for img, suf in ((nd, ""), (shd, "_shadow"), (cap, "_cap"), (gl, "_glass")): S.save(os.path.join(ASSETS, f"{nm}{suf}.png"), img)
            json.dump(dict(pivot=pv / 2), open(os.path.join(HERE, f".{nm}.json"), "w"))
    # Flagellant's layers, from its own render
    if FLAG:
        for f in os.listdir(FLAG):
            if f.endswith(".png") and not f.startswith(("preview", "side", "composite")):
                to = dict(pivot="needle_cap", glass="needle_glass").get(f[:-4], f[:-4])
                shutil.copy(os.path.join(FLAG, f), os.path.join(ASSETS, "fl_" + to + ".png"))
        shutil.copy(os.path.join(FLAG, "layout.json"), os.path.join(HERE, ".fl_layout.json"))
    write_header()

def strip_size(path):
    im = Image.open(path); return im.size

def write_header():
    out = ["#pragma once", "", "// Made by art/rack.py from the faceplate specs: do not edit by hand.",
           "// Where each card's controls and meters sit on its rendered faceplate (bay points, 219 x 500), and the images they use",
           "// (Assets/, at 2x). The editor only places, turns and lights these images.", "",
           "#include <vector>", "", "namespace snc::art", "{",
           "    enum Kind { knob, sel, toggle, button, needle, lamp, ladder, grid, flame, overlay, eye, slider, dial, spin, glow };",
           "    enum Src { none, mod, lufs, level, cut };",
           "    struct Ctl",
           "    {",
           "        Kind kind; const char* param = nullptr; float x = 0, y = 0;",
           "        const char* img = nullptr; int frame = 0; float r = 0;          // the strip and the size of one frame (2x px), the hit radius",
           "        std::vector<int> choiceFrames {};                                // sel: the frame for each choice",
           "        Src src = none; int k = 0; float lo = 0, hi = 1; int curve = 0;  // meters: what they read, mapped to 0..1",
           "        float a0 = 0, a1 = 0, pivot = 0;                                 // needle: its swing (degrees) and pivot in the image (2x px)",
           "        float dx = 0, dy = 0; int n = 1, rows = 1; bool invert = false, each = false;   // ladders and grids",
           "        const char* lit = nullptr;                                       // the lit lamp (or lamps, comma separated, per row)",
           "        bool flicker = false;                                            // glow and dial: a candle's flicker, a needle's tremble",
           "    };",
           "    struct Panel { int id; const char* plate; std::vector<Ctl> ctls; };", "",
           "    inline const std::vector<Panel>& panels()", "    {", "        static const std::vector<Panel> p = {"]
    def res(n): return n.replace(".", "_").replace("-", "_")
    for name, s in SPECS.items():
        rd = os.path.join(HERE, "blender", "out", name.lower(), "sanctum.json")
        if os.path.exists(rd):     # redesigned in Blender: rows, plate and strips come from art/blender/export.py
            j = json.load(open(rd))
            out.append(f'            {{ {j["id"]}, "{j["plate"]}", {{')
            out += ["                " + r + "," for r in j["rows"]]
            out.append("            } },")
            continue
        rows = []
        for c in s["controls"]:
            t = c["type"]; x, y = c["x"] / K, c["y"] / K
            if t in ("knob", "sel"):
                img = f"knob_{c['fam']}_{c['size']}{'_seal' if c.get('seal') else ''}.png"
                fw = strip_size(os.path.join(ASSETS, img))[0]
                R = P.SIZES[c["size"]] / K
                cf = ""
                if t == "sel": cf = "{" + ", ".join(str(int(round((a + 135) / 270 * (P.FRAMES - 1)))) for a in c["angles"]) + "}"
                rows.append(f'{{ {t}, "{c["pid"]}", {x:g}f, {y:g}f, "{res(img)}", {fw}, {R + 3:g}f, {cf or "{}"} }}')
            elif t == "toggle":
                img = f"toggle_{c['metal']}.png"; fw = strip_size(os.path.join(ASSETS, img))[0]
                rows.append(f'{{ toggle, "{c["pid"]}", {x:g}f, {y:g}f, "{res(img)}", {fw}, 9.0f }}')
            elif t == "button":
                img = f"button_{c['colour']}.png"; fw = strip_size(os.path.join(ASSETS, img))[0]
                rows.append(f'{{ button, "{c["pid"]}", {x:g}f, {y:g}f, "{res(img)}", {fw}, 7.0f, {{}}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "{res("lamp_" + c["lamp"] + ".png")}" }}')
            elif t == "needle":
                ink = tuple(c.get("faceink", (0.03, 0.025, 0.02)))
                nm = f"needle_{c['r']}" + ("_light" if ink[0] > 0.3 else "")
                pv = json.load(open(os.path.join(HERE, f".{nm}.json")))["pivot"]
                src = c["src"]
                rows.append(f'{{ needle, nullptr, {x:g}f, {y:g}f, "{res(nm + ".png")}", 0, 0, {{}}, {src[0]}, {src[1] if len(src) > 1 else 0}, {c["lo"]:g}f, {c["hi"]:g}f, {c["curve"]}, {c["a0"]:g}f, {c["a1"]:g}f, {pv:g}f }}')
            elif t in ("lamp", "ladder", "grid"):
                src = c["src"]; k = src[1] if len(src) > 1 else 0
                cols = c["colours"] if t != "lamp" else [c["colour"]]
                if not isinstance(cols, list): cols = [cols]
                lit = ",".join(res(f"lamp_{q}.png") for q in cols)
                r = c.get("r", 11) / K
                if t == "lamp":
                    rows.append(f'{{ lamp, nullptr, {x:g}f, {y:g}f, nullptr, 0, {r:g}f, {{}}, {src[0]}, {k}, {c["lo"]:g}f, {c["hi"]:g}f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "{lit}" }}')
                elif t == "ladder":
                    rows.append(f'{{ ladder, nullptr, {x:g}f, {y:g}f, nullptr, 0, {r:g}f, {{}}, {src[0]}, {k}, {c["lo"]:g}f, {c["hi"]:g}f, 0, 0, 0, 0, {c["dx"] / K:g}f, {c["dy"] / K:g}f, {c["n"]}, 1, {str(bool(c.get("invert"))).lower()}, {str(bool(c.get("each"))).lower()}, "{lit}" }}')
                else:
                    rows.append(f'{{ grid, nullptr, {x:g}f, {y:g}f, nullptr, 0, {r:g}f, {{}}, {src[0]}, 0, {c["lo"]:g}f, {c["hi"]:g}f, 0, 0, 0, 0, {c["dx"] / K:g}f, {c["dy"] / K:g}f, {c["cols"]}, {c["rows"]}, false, false, "{lit}" }}')
        out.append(f'            {{ {s["id"]}, "plate_{name.lower()}_jpg", {{')
        out += ["                " + r + "," for r in rows]
        out.append("            } },")
    # Flagellant
    fl = os.path.join(HERE, ".fl_layout.json")
    if os.path.exists(fl):
        lay = json.load(open(fl)); L = lay["layout"]
        z = 1.4 if lay.get("bay", [146])[0] > 146 else 1.0          # the wide plate has bigger parts: grow their hit areas
        rows = []
        pids = dict(vow="fl_vow", penance="fl_penance", omen="fl_omen", absolution="fl_absolution", tithe="fl_tithe", communion="fl_communion", veil="fl_veil")
        for kb in L["knobs"]:
            nm = "knob_" + kb["id"]; fw = lay["strips"][nm] // 2
            rows.append(f'{{ knob, "{pids[kb["id"]]}", {kb["x"] / K:g}f, {kb["y"] / K:g}f, "fl_{nm}_png", {fw}, {kb["R"] / K + 3:g}f, {{}} }}')
        v = L["voice"]; rows.append(f'{{ sel, "fl_voice", {v["x"] / K:g}f, {v["y"] / K:g}f, "fl_lever_png", {lay["lever"] // 2}, {14 * z:g}f, {{0, 1, 2}} }}')
        t = L["toggle"]; rows.append(f'{{ toggle, "fl_sacrifice", {t["x"] / K:g}f, {t["y"] / K:g}f, "fl_toggle_png", {lay["toggle"] // 2}, {9 * z:g}f }}')
        b = L["button"]; rows.append(f'{{ button, "fl_confess", {b["x"] / K:g}f, {b["y"] / K:g}f, "fl_button_png", {lay["button"] // 2}, {8 * z:g}f }}')
        m = L["meter"]
        rows.append(f'{{ needle, nullptr, {m["x"] / K:g}f, {m["y"] / K:g}f, "fl_needle_png", 0, 0, {{}}, mod, 0, 0.0f, 20.0f, 1, -58.0f, 58.0f, {lay["needle_pivot"] / 2:g}f }}')
        c = L["candle"]; rows.append(f'{{ flame, nullptr, {c["x"] / K:g}f, {c["y"] / K:g}f, "fl_flame_png", 0, 0, {{}}, mod, 2, 0.0f, 1.0f }}')
        for i, g in enumerate(L["guilt"]):
            rows.append(f'{{ lamp, nullptr, {g["x"] / K:g}f, {g["y"] / K:g}f, nullptr, 0, {g["r"] / K:g}f, {{}}, mod, 1, {i * 0.2:g}f, {i * 0.2 + 0.2:g}f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "fl_lamp_png" }}')
        rows.append('{ overlay, nullptr, 0.0f, 0.0f, "fl_soot_png", 0, 0, {}, mod, 1, 0.0f, 1.0f }')
        sx, sy = L["sigil"]; rows.append(f'{{ eye, "fl_heresy", {sx / K:g}f, {(sy + 10) / K:g}f, "fl_eye_glow_png", 0, {12 * z:g}f }}')
        out.append('            { 22, "fl_plate_png", {')
        out += ["                " + r + "," for r in rows]
        out.append("            } },")
    out += ["        };", "        return p;", "    }", "", "    inline const Panel* panel (int id)", "    {",
            "        for (auto& p : panels()) if (p.id == id) return &p;", "        return nullptr;", "    }", "}", ""]
    import re
    txt = re.sub(r"(?<![\w.])(-?\d+)f\b", r"\1.0f", "\n".join(out))
    open(HEADER, "w").write(txt)
    print("header", HEADER)

if __name__ == "__main__":
    main()
