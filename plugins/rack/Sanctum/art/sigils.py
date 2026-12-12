"""Sanctum's sigils, drawn as engraving masks (the renderer cuts them into the plate and inlays them; nothing here is
shown as drawn). Each is fine double linework with a forged, slightly uneven edge.

sigil_mask(kind, W, H, cx, cy, s, rng) -> (mask 0..1, eye mask or None)
kinds: eye (Flagellant), hand (the EQ), candle (the reverb), skull (the tape), crown (the preamp)
"""
import numpy as np
from PIL import Image, ImageDraw
import sart as S

SS = 3   # supersampling for the drawing

def _canvas(W, H): return Image.new("L", (int(W * SS), int(H * SS)), 0)

class Pen:
    def __init__(self, W, H, cx, cy, s):
        self.im = _canvas(W, H); self.d = ImageDraw.Draw(self.im); self.cx, self.cy, self.s = cx, cy, s
    def P(self, x, y): return ((self.cx + x * self.s) * SS, (self.cy + y * self.s) * SS)
    def line(self, pts, w): self.d.line([self.P(*p) for p in pts], fill=255, width=max(1, int(round(w * SS))), joint="curve")
    def poly(self, pts, w=None, fill=False):
        Q = [self.P(*p) for p in pts]
        if fill: self.d.polygon(Q, fill=255)
        else: self.d.line(Q + [Q[0]], fill=255, width=max(1, int(round(w * SS))), joint="curve")
    def ellipse(self, x0, y0, x1, y1, w=None, fill=False):
        a, b = self.P(x0, y0), self.P(x1, y1)
        if fill: self.d.ellipse([a, b], fill=255)
        else: self.d.ellipse([a, b], outline=255, width=max(1, int(round(w * SS))))
    def arc(self, x0, y0, x1, y1, a0, a1, w):
        self.d.arc([self.P(x0, y0), self.P(x1, y1)], a0, a1, fill=255, width=max(1, int(round(w * SS))))
    def dot(self, x, y, r): self.ellipse(x - r, y - r, x + r, y + r, fill=True)
    def mask(self, W, H): return S.arr(self.im.resize((int(W), int(H)), Image.LANCZOS))

def _curve(f, a, b, n=40): return [f(t) for t in np.linspace(a, b, n)]

def _forge(m, rng, amp=1.3, rough=0.18):
    """Hammered edges: push the drawing about by low noise, then let the edge wander."""
    H, W = m.shape
    dx = S.fbm(rng, (H, W), (6, 14, 30, 60)) * amp; dy = S.fbm(rng, (H, W), (6, 14, 30, 60)) * amp
    yy, xx = np.mgrid[0:H, 0:W]
    xs = np.clip(xx + dx, 0, W - 1.001); ys = np.clip(yy + dy, 0, H - 1.001)
    i, j = ys.astype(int), xs.astype(int); fy, fx = ys - i, xs - j
    w = (m[i, j] * (1 - fx) * (1 - fy) + m[i, np.minimum(j + 1, W - 1)] * fx * (1 - fy)
         + m[np.minimum(i + 1, H - 1), j] * (1 - fx) * fy + m[np.minimum(i + 1, H - 1), np.minimum(j + 1, W - 1)] * fx * fy)
    edge = S.blur(rng.r.randn(H, W), 0.9) * rough
    return np.clip((w - 0.5 + edge) * 2.2 + 0.5, 0, 1) * (w > 0.05)

def sigil_mask(kind, W, H, cx, cy, s, rng):
    p = Pen(W, H, cx, cy, s); eye = None
    lw, fw = 3.2 / 44 * s / 1.0, 1.6 / 44 * s       # main and fine strokes (in sigil units * s)
    lw, fw = 3.2, 1.6
    if kind == "eye":
        T = [(0, -1.0), (-1.10, 0.80), (1.10, 0.80)]
        p.poly(T, lw)
        Ti = [(0, -0.80), (-0.86, 0.68), (0.86, 0.68)]
        p.poly(Ti, fw)
        for (x, y), (ox, oy) in zip(T, [(0, -1), (-0.8, 0.6), (0.8, 0.6)]):     # small rays off the corners
            for k in (-1, 0, 1):
                a = np.arctan2(oy, ox) + k * 0.35
                p.line([(x + 0.10 * np.cos(a), y + 0.10 * np.sin(a)), (x + (0.26 if k == 0 else 0.19) * np.cos(a), y + (0.26 if k == 0 else 0.19) * np.sin(a))], fw)
        # the eye: an almond of two arcs, lashes, an iris ring, a pupil
        up = _curve(lambda t: (t, 0.24 - 0.30 * np.cos(np.pi * t / 1.04) * 0.0 - 0.22 * (1 - (t / 0.56) ** 2)), -0.56, 0.56)
        lo = _curve(lambda t: (t, 0.24 + 0.16 * (1 - (t / 0.56) ** 2)), -0.56, 0.56)
        p.line(up, lw * 0.85); p.line(lo, lw * 0.75)
        for t in np.linspace(-0.36, 0.36, 5):
            y0 = 0.24 - 0.22 * (1 - (t / 0.56) ** 2)
            p.line([(t, y0 - 0.02), (t * 1.25, y0 - 0.14)], fw)
        p.ellipse(-0.17, 0.10, 0.17, 0.38, w=fw)
        p.dot(0, 0.24, 0.10)
        # the pendulum: a staff, a cross bar, little bead ends
        p.line([(0, 0.92), (0, 1.45)], lw * 0.85); p.line([(-0.18, 1.08), (0.18, 1.08)], lw * 0.8)
        for x, y in ((-0.18, 1.08), (0.18, 1.08), (0, 1.47)): p.dot(x, y, 0.045)
        em = Pen(W, H, cx, cy, s); em.ellipse(-0.42, 0.06, 0.42, 0.42, fill=True); eye = em.mask(W, H)
    elif kind == "hand":
        # an open hand, palm out, with an eye in the palm
        fingers = [(-0.52, -0.30, -0.62, -0.92), (-0.20, -0.42, -0.23, -1.18), (0.10, -0.42, 0.11, -1.24), (0.40, -0.36, 0.47, -1.05)]
        for x0, y0, x1, y1 in fingers:
            d = np.array([x1 - x0, y1 - y0]); d /= np.linalg.norm(d); nx, ny = -d[1] * 0.13, d[0] * 0.13
            p.line([(x0 + nx, y0 + ny), (x1 + nx, y1 + ny)], lw); p.line([(x0 - nx, y0 - ny), (x1 - nx, y1 - ny)], lw)
            p.arc(x1 - 0.13, y1 - 0.13, x1 + 0.13, y1 + 0.13, 180 + np.rad2deg(np.arctan2(d[1], d[0])) - 90 - 180, np.rad2deg(np.arctan2(d[1], d[0])) + 90 - 180 + 180, lw)
            p.line([(x0 + 0.5 * (x1 - x0) - nx, y0 + 0.5 * (y1 - y0) - ny), (x0 + 0.5 * (x1 - x0) + nx, y0 + 0.5 * (y1 - y0) + ny)], fw)   # a knuckle crease
        # the thumb, out to the side
        p.line([(-0.66, 0.30), (-0.98, -0.12), (-1.02, -0.34)], lw); p.line([(-0.62, 0.02), (-0.80, -0.20), (-0.80, -0.36)], lw)
        p.arc(-1.04, -0.48, -0.78, -0.22, 180, 360, lw)
        # the palm and wrist
        p.line([(-0.65, -0.17), (-0.66, 0.30), (-0.50, 0.78), (-0.36, 1.06)], lw)
        p.line([(0.53, -0.43), (0.60, 0.20), (0.44, 0.78), (0.32, 1.06)], lw)
        p.line([(-0.44, 1.14), (0.40, 1.14)], fw); p.line([(-0.40, 1.24), (0.36, 1.24)], fw)
        p.arc(-0.36, -0.02, 0.36, 0.40, 200, 340, lw * 0.85); p.arc(-0.36, 0.06, 0.36, 0.48, 20, 160, lw * 0.75)
        p.dot(0, 0.21, 0.08)
        for k in range(7):
            a = np.deg2rad(-90 + (k - 3) * 22); p.dot(0.02 + 1.42 * np.cos(a), 0.0 + 1.42 * np.sin(a) + 0.15, 0.035)
    elif kind == "candle":
        # a tall taper in a dish, wax running down, a double flame and rays
        p.line([(-0.26, -0.30), (-0.26, 0.86)], lw); p.line([(0.26, -0.30), (0.26, 0.86)], lw)
        p.arc(-0.26, -0.40, 0.26, -0.20, 180, 360, lw)
        drips = [(-0.26, -0.26, 0.10), (-0.08, -0.24, 0.42), (0.12, -0.25, 0.22), (0.26, -0.27, 0.58)]
        for x, y, L in drips:
            p.line([(x, y), (x + 0.01, y + L)], fw * 1.2); p.dot(x + 0.01, y + L + 0.03, 0.045)
        p.arc(-0.74, 0.70, 0.74, 1.10, 0, 180, lw); p.line([(-0.74, 0.90), (0.74, 0.90)], lw)
        p.line([(-0.12, 1.10), (-0.20, 1.34)], lw * 0.8); p.line([(0.12, 1.10), (0.20, 1.34)], lw * 0.8); p.line([(-0.30, 1.34), (0.30, 1.34)], lw * 0.8)
        fl = _curve(lambda t: (0.20 * np.sin(np.pi * t) ** 1.2 * (1 if t < 0.999 else 0) * (1.0) , -0.36 - 0.78 * t), 0, 1)
        left = [(-x, y) for x, y in fl]
        p.line(fl, lw * 0.9); p.line(left, lw * 0.9)
        fi = _curve(lambda t: (0.08 * np.sin(np.pi * t), -0.40 - 0.44 * t), 0, 1)
        p.line(fi, fw); p.line([(-x, y) for x, y in fi], fw)
        p.line([(0, -0.30), (0, -0.40)], fw)
        for k in range(9):
            a = np.deg2rad(-90 + (k - 4) * 20)
            r0, r1 = (0.52, 0.74) if k % 2 == 0 else (0.56, 0.66)
            p.line([(r0 * np.cos(a), -0.70 + r0 * np.sin(a)), (r1 * np.cos(a), -0.70 + r1 * np.sin(a))], fw)
    elif kind == "skull":
        # a skull, the crown of it cracked
        cr = _curve(lambda t: (0.82 * np.sin(t), -0.14 - 0.86 * np.cos(t)), -2.15, 2.15, 60)
        p.line(cr, lw)
        p.line([cr[-1], (0.56, 0.50), (0.44, 0.72)], lw); p.line([cr[0], (-0.56, 0.50), (-0.44, 0.72)], lw)
        p.line([(-0.44, 0.72), (-0.44, 1.02), (0.44, 1.02), (0.44, 0.72)], lw)
        for x in np.linspace(-0.33, 0.33, 6): p.line([(x, 0.74), (x, 1.00)], fw)
        p.line([(-0.44, 0.86), (0.44, 0.86)], fw)
        for sx in (-1, 1):
            p.poly([(sx * 0.12, 0.10), (sx * 0.50, -0.02), (sx * 0.54, 0.26), (sx * 0.28, 0.40), (sx * 0.12, 0.30)], fill=True)
        p.poly([(0, 0.42), (-0.10, 0.62), (0.10, 0.62)], fill=True)
        p.line([(0.06, -0.99), (-0.04, -0.78), (0.10, -0.60), (-0.08, -0.40), (0.02, -0.22), (-0.06, -0.04)], lw * 0.7)
        p.line([(0.10, -0.60), (0.34, -0.66), (0.48, -0.56), (0.62, -0.62)], fw); p.line([(-0.08, -0.40), (-0.30, -0.36), (-0.46, -0.48)], fw)
        p.line([(-0.04, -0.78), (-0.24, -0.84)], fw); p.line([(0.34, -0.66), (0.40, -0.80)], fw)
        p.arc(-0.66, -0.92, 0.66, 0.30, 215, 325, fw)
    elif kind == "crown":
        # a crown with three points, ram's horns curling from its sides, jewels
        p.line([(-0.72, 0.42), (0.72, 0.42)], lw); p.line([(-0.72, 0.62), (0.72, 0.62)], lw)
        p.line([(-0.72, 0.42), (-0.72, 0.62)], lw); p.line([(0.72, 0.42), (0.72, 0.62)], lw)
        pts = [(-0.72, 0.42), (-0.66, -0.20), (-0.36, 0.14), (0, -0.52), (0.36, 0.14), (0.66, -0.20), (0.72, 0.42)]
        p.line(pts, lw)
        for x, y in ((-0.66, -0.20), (0, -0.52), (0.66, -0.20)): p.dot(x, y - 0.10, 0.075)
        for x in (-0.42, 0, 0.42): p.ellipse(x - 0.07, 0.45, x + 0.07, 0.59, fill=True)
        p.line([(0, -0.30), (0, 0.06)], fw); p.line([(-0.10, -0.16), (0.10, -0.16)], fw)
        for sx in (-1, 1):
            hr = _curve(lambda t: (sx * (0.70 + 0.62 * np.sin(np.pi * t * 0.80)), 0.40 - 1.45 * t + 0.10 * np.sin(np.pi * t)), 0, 1, 50)
            hi = _curve(lambda t: (sx * (0.70 + 0.42 * np.sin(np.pi * t * 0.80)), 0.20 - 1.10 * t + 0.05 * np.sin(np.pi * t)), 0.05, 0.95, 50)
            p.line(hr, lw); p.line(hi, fw)
            for t in np.linspace(0.15, 0.85, 6):
                a, b = hr[int(t * 49)], hi[int(t * 47)]
                p.line([a, b], fw)
        p.line([(-0.30, 0.82), (0, 0.98), (0.30, 0.82)], fw)
        p.dot(0, 1.06, 0.05)
    m = p.mask(W, H)
    return _forge(m, rng), eye

def engrave(hgt, mask, depth=4.0):
    """Cut the channel, sit the inlay a little below the surface, leave a hammered burr round it. Returns new heights."""
    ch = np.clip(S.blur(mask, 1.2) * 1.8, 0, 1)
    burr = np.clip(S.blur(ch, 4.0) - S.blur(ch, 1.2), 0, 1)
    return hgt - depth * ch + (depth - 1.2) * S.blur(mask, 0.45) + 0.9 * burr

def tile(kind, rng, size=320, s=96):
    """A square of the cracked iron with one sigil cut and inlaid, lit from the top-left. For the contact sheet."""
    W = H = size
    base = 1.4 * S.fbm(rng, (H, W), (1.5, 5, 16, 60), (0.25, 0.3, 0.3, 0.15)) + 0.5 * S.blur(rng.r.randn(H, W), 0.7)
    m, _ = sigil_mask(kind, W, H, W / 2, H / 2 - 4, s, rng)
    h = S.blur(engrave(base, m), 0.5)
    IRON = np.array([0.030, 0.028, 0.026]); GOLD = np.array([0.58, 0.40, 0.14])
    var = S.fbm(rng, (H, W), (4, 16, 50, 140))
    alb = IRON[None, None] * (1 + 0.45 * var)[..., None]
    gm = np.clip(m * 1.2, 0, 1)
    gv = np.clip(0.75 + 0.5 * S.fbm(rng, (H, W), (2, 6, 20, 60)), 0.3, 1.3)
    # the inlay is darker where it sits deep and polished on its crown
    alb = alb * (1 - gm[..., None]) + GOLD[None, None] * gv[..., None] * gm[..., None]
    soot = S.blur(np.clip(S.blur(m, 3) * 2 - m, 0, 1), 3)
    col = S.light(h, alb, 0.10 + 0.6 * gm, 16 + 20 * gm)
    col = col * (1 - 0.35 * soot[..., None])
    return np.dstack([col, np.ones((H, W))])
