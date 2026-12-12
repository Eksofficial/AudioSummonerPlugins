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
    elif kind == "scales":
        # a confessor's balance: a finial post, a curled beam, chains to two pans; a heart weighed against a feather
        p.line([(0, -1.02), (0, 0.98)], lw); p.dot(0, -1.10, 0.07); p.line([(-0.12, -0.92), (0.12, -0.92)], fw)
        p.poly([(-0.36, 1.18), (0.36, 1.18), (0.10, 0.96), (-0.10, 0.96)], fw); p.line([(-0.50, 1.22), (0.50, 1.22)], lw)
        p.line([(-1.02, -0.62), (1.02, -0.62)], lw); p.ellipse(-0.08, -0.70, 0.08, -0.54, fill=True)
        for sx in (-1, 1):
            p.arc(sx * 1.02 - 0.10, -0.80, sx * 1.02 + 0.10, -0.60, 0, 360, fw)
            for ox in (-0.34, 0, 0.34): p.line([(sx * 1.02, -0.56), (sx * 0.98 + ox, 0.22)], fw)
            p.arc(sx * 0.98 - 0.42, -0.02, sx * 0.98 + 0.42, 0.42, 0, 180, lw); p.line([(sx * 0.98 - 0.42, 0.20), (sx * 0.98 + 0.42, 0.20)], fw)
        hx = -0.98   # the heart
        p.arc(hx - 0.20, -0.06, hx, 0.12, 180, 360, fw); p.arc(hx, -0.06, hx + 0.20, 0.12, 180, 360, fw)
        p.line([(hx - 0.20, 0.03), (hx, 0.20), (hx + 0.20, 0.03)], fw)
        fx = 0.98    # the feather
        p.line(_curve(lambda t: (fx - 0.05 + 0.10 * t, 0.16 - 0.50 * t), 0, 1, 12), fw)
        for t in np.linspace(0.15, 0.9, 6):
            x0, y0 = fx - 0.05 + 0.10 * t, 0.16 - 0.50 * t; p.line([(x0, y0), (x0 - 0.14, y0 + 0.06)], fw * 0.8); p.line([(x0, y0), (x0 + 0.13, y0 + 0.05)], fw * 0.8)
        for k in range(15):
            a = np.deg2rad(-160 + k * 10); p.dot(1.42 * np.cos(a), 0.10 + 1.42 * np.sin(a), 0.03)
    elif kind == "mandorla":
        # an eye in a vesica of light: rays, lashes, a weeping eye
        for sc_, w_ in ((1.0, lw), (0.88, fw)):
            c_, R_ = 0.4145 * sc_, 1.3645 * sc_; amax = np.arcsin(1.30 * sc_ / R_)
            for sx in (-1, 1):
                p.line(_curve(lambda a: (sx * (-c_ + R_ * np.cos(a)), R_ * np.sin(a)), -amax, amax, 60), w_)
        p.line(_curve(lambda t: (t, -0.30 * (1 - (t / 0.70) ** 2)), -0.70, 0.70), lw)
        p.line(_curve(lambda t: (t, 0.22 * (1 - (t / 0.70) ** 2)), -0.70, 0.70), lw)
        p.ellipse(-0.24, -0.28, 0.24, 0.20, w=lw); p.ellipse(-0.15, -0.19, 0.15, 0.11, w=fw); p.dot(0, -0.04, 0.08)
        for t in np.linspace(-0.5, 0.5, 7):
            y0 = -0.30 * (1 - (t / 0.70) ** 2); p.line([(t, y0 - 0.02), (t * 1.2, y0 - 0.18)], fw)
        for k in range(16):
            a = np.deg2rad(k * 22.5); r1 = 0.62 if k % 2 == 0 else 0.48
            if abs(np.sin(a)) < 0.45: continue
            p.line([(0.34 * np.cos(a), -0.04 + 0.34 * np.sin(a) * 1.8), (r1 * np.cos(a) * 1.0, -0.04 + r1 * np.sin(a) * 1.65)], fw)
        for k, y in enumerate((0.42, 0.62, 0.86)): p.dot(0.05 * (k % 2), y, 0.05 - 0.01 * k)
        for y in (-1.30, 1.30): p.dot(0, y + (0.10 if y < 0 else -0.10) * 0, 0.06)
    elif kind == "ouroboros":
        # a serpent eating its tail round a tape reel
        p.arc(-0.92, -0.92, 0.92, 0.92, -60, 250, lw); p.arc(-0.72, -0.72, 0.72, 0.72, -60, 250, lw)
        for k in range(26):
            a = np.deg2rad(-58 + k * 11.8); p.line([(0.74 * np.cos(a), 0.74 * np.sin(a)), (0.90 * np.cos(a + 0.08), 0.90 * np.sin(a + 0.08))], fw * 0.8)
        a0 = np.deg2rad(-62); hx, hy = 0.82 * np.cos(a0), 0.82 * np.sin(a0)
        p.poly([(hx - 0.10, hy - 0.26), (hx + 0.34, hy - 0.30), (hx + 0.44, hy - 0.08), (hx + 0.22, hy + 0.10), (hx - 0.12, hy + 0.12)], lw)
        p.dot(hx + 0.18, hy - 0.16, 0.05); p.line([(hx + 0.44, hy - 0.08), (hx + 0.58, hy - 0.04), (hx + 0.64, hy - 0.12)], fw)
        at = np.deg2rad(250); p.line([(0.82 * np.cos(at), 0.82 * np.sin(at)), (0.70 * np.cos(at + 0.25), 0.70 * np.sin(at + 0.25))], fw)
        p.ellipse(-0.50, -0.50, 0.50, 0.50, w=fw); p.ellipse(-0.14, -0.14, 0.14, 0.14, w=lw)
        for k in range(3):
            a = np.deg2rad(90 + k * 120)
            p.ellipse(0.30 * np.cos(a) - 0.11, 0.30 * np.sin(a) - 0.11, 0.30 * np.cos(a) + 0.11, 0.30 * np.sin(a) + 0.11, w=fw)
        for k in range(12):
            a = np.deg2rad(k * 30 + 15); p.dot(1.10 * np.cos(a), 1.10 * np.sin(a), 0.035)
    elif kind == "irons":
        # two branding irons crossed over a fire
        for sx in (-1, 1):
            p.line([(sx * -0.95, 1.05), (sx * 0.70, -0.70)], lw)
            p.ellipse(sx * -0.95 - 0.14, 1.05 - 0.14, sx * -0.95 + 0.14, 1.05 + 0.14, w=fw)
            bx, by = sx * 0.80, -0.82
            p.poly([(bx - 0.22, by - 0.22), (bx + 0.22, by - 0.22), (bx + 0.22, by + 0.22), (bx - 0.22, by + 0.22)], fw)
            p.line([(bx - 0.14, by), (bx + 0.14, by)], fw); p.line([(bx, by - 0.14), (bx, by + 0.14)], fw)
            p.line([(sx * -0.70, 0.80), (sx * -0.58, 0.68)], lw * 1.4)
        for ox, h_, w_ in ((0, 0.95, 0.26), (-0.30, 0.60, 0.18), (0.30, 0.66, 0.18)):
            p.line(_curve(lambda t: (ox + w_ * np.sin(np.pi * t) * (1 - t * 0.4), 0.70 - h_ * t), 0, 1, 20), fw)
            p.line(_curve(lambda t: (ox - w_ * np.sin(np.pi * t) * (1 - t * 0.4), 0.70 - h_ * t), 0, 1, 20), fw)
        p.line([(-0.62, 0.74), (0.62, 0.74)], lw)
        for x, y in ((-0.5, -0.1), (0.46, -0.24), (0.12, -0.60), (-0.2, -0.42)): p.dot(x, y, 0.035)
        p.arc(-1.30, -1.30, 1.30, 1.30, 200, 340, fw); p.arc(-1.30, -1.30, 1.30, 1.30, 20, 160, fw)
    elif kind == "padlock":
        # a padlock with a keyhole, in a laurel wreath, tied with a ribbon
        p.arc(-0.36, -0.92, 0.36, -0.20, 180, 360, lw); p.line([(-0.36, -0.56), (-0.36, -0.20)], lw); p.line([(0.36, -0.56), (0.36, -0.20)], lw)
        p.arc(-0.24, -0.80, 0.24, -0.32, 180, 360, fw)
        p.poly([(-0.56, -0.20), (0.56, -0.20), (0.56, 0.52), (-0.56, 0.52)], lw); p.poly([(-0.46, -0.10), (0.46, -0.10), (0.46, 0.42), (-0.46, 0.42)], fw)
        p.dot(0, 0.05, 0.10); p.poly([(-0.06, 0.08), (0.06, 0.08), (0.10, 0.30), (-0.10, 0.30)], fill=True)
        for sx in (-1, 1):
            br = _curve(lambda t: (sx * (0.40 + 0.62 * np.sin(np.pi * 0.55 * t + 0.3)), 0.98 - 1.70 * t), 0, 1, 30)
            p.line(br, fw * 1.2)
            for k in range(1, 9):
                x, y = br[int(k * 3.4)]
                for side in (-1, 1):
                    p.ellipse(x + side * 0.03 - 0.07, y - 0.10, x + side * 0.03 + 0.07, y + 0.02, w=fw * 0.8) if side * sx > 0 else p.ellipse(x + side * 0.12 - 0.06, y - 0.06, x + side * 0.12 + 0.06, y + 0.06, w=fw * 0.8)
        p.line([(-0.20, 0.98), (0, 0.88), (0.20, 0.98)], lw); p.line([(-0.06, 0.90), (-0.30, 1.22)], fw); p.line([(0.06, 0.90), (0.30, 1.22)], fw)
    elif kind == "moon":
        # a crescent moon cradling one flame, ringed by seven stars
        p.arc(-0.80, -0.80, 0.80, 0.80, 20, 160, lw); p.arc(-0.66, -0.98, 0.66, 0.50, 32, 148, lw)
        p.line([(0.75, 0.28), (0.60, 0.32)], fw); p.line([(-0.75, 0.28), (-0.60, 0.32)], fw)
        fl = _curve(lambda t: (0.18 * np.sin(np.pi * t), 0.40 - 0.80 * t), 0, 1)
        p.line(fl, lw * 0.85); p.line([(-x, y) for x, y in fl], lw * 0.85)
        p.line(_curve(lambda t: (0.07 * np.sin(np.pi * t), 0.36 - 0.44 * t), 0, 1), fw); p.line(_curve(lambda t: (-0.07 * np.sin(np.pi * t), 0.36 - 0.44 * t), 0, 1), fw)
        for k in range(7):
            a = np.deg2rad(-160 + k * 23.3); x, y = 1.18 * np.cos(a), 0.10 + 1.18 * np.sin(a)
            r = 0.11 if k % 3 == 0 else 0.08
            p.line([(x - r, y), (x + r, y)], fw); p.line([(x, y - r), (x, y + r)], fw); p.dot(x, y, 0.025)
        for k in range(3): p.dot(-0.24 + 0.24 * k, 1.02 + 0.10 * (k % 2), 0.04)
    elif kind == "veil":
        # a veiled head under a pointed arch, the cloth falling in folds, three tears beneath
        p.line(_curve(lambda t: (-0.95 + 1.9 * t, -0.05 - 1.15 * np.sin(np.pi * t) ** 0.6), 0, 1, 60), lw)
        p.line([(-0.95, -0.05), (-0.95, 1.15)], lw); p.line([(0.95, -0.05), (0.95, 1.15)], lw); p.line([(-1.05, 1.15), (1.05, 1.15)], lw)
        p.ellipse(-0.30, -0.62, 0.30, 0.02, w=fw)                                   # the head under the cloth
        p.line(_curve(lambda t: (-0.62 + 1.24 * t, -0.52 - 0.32 * np.sin(np.pi * t)), 0, 1, 40), lw)
        for sx in (-1, 1):
            p.line(_curve(lambda t: (sx * (0.62 + 0.12 * t + 0.06 * np.sin(6 * t)), -0.52 + 1.45 * t), 0, 1, 30), lw)
            for k in range(3): p.line(_curve(lambda t: (sx * (0.20 + 0.14 * k + 0.05 * np.sin(5 * t + k)), -0.02 + (0.9 - 0.1 * k) * t), 0, 1, 20), fw)
        p.line(_curve(lambda t: (-0.74 + 1.48 * t, 0.93 + 0.05 * np.sin(np.pi * 6 * t)), 0, 1, 50), fw)
        for x in (-0.18, 0, 0.18): p.line([(x, 1.22), (x, 1.34)], fw); p.dot(x, 1.38, 0.035)
        for k in range(9): a = np.deg2rad(-150 + k * 15); p.dot(1.25 * np.cos(a) * 0.95, -0.05 + 1.25 * np.sin(a), 0.03)
    elif kind == "grille":
        # a confessional grille in a quatrefoil frame, a cross stitched over the mouth below it
        for a, b, a0, a1 in ((-0.52, 0, 90, 270), (0.52, 0, -90, 90), (0, -0.52, 180, 360), (0, 0.52, 0, 180)):
            p.arc(a - 0.52, b - 0.52, a + 0.52, b + 0.52, a0 - 40, a1 + 40, lw)
        p.ellipse(-0.62, -0.62, 0.62, 0.62, w=fw)
        R_ = 0.56
        for k in range(-5, 6):
            o = k * 0.14 * np.sqrt(2)
            if abs(o) >= R_: continue
            h_ = np.sqrt(R_ ** 2 - o ** 2)
            for s_ in (1, -1):   # chords at +-45 degrees
                c_, d_ = np.array([o / np.sqrt(2), s_ * -o / np.sqrt(2)]), np.array([1, s_]) / np.sqrt(2)
                p.line([tuple(c_ - h_ * d_), tuple(c_ + h_ * d_)], fw * 0.8)
        p.line(_curve(lambda t: (-0.34 + 0.68 * t, 1.38 + 0.08 * np.sin(np.pi * t)), 0, 1), lw)
        for x in np.linspace(-0.26, 0.26, 5): p.line([(x - 0.05, 1.30), (x + 0.05, 1.46)], fw); p.line([(x + 0.05, 1.30), (x - 0.05, 1.46)], fw)
        p.line([(0, -1.40), (0, -1.14)], fw); p.line([(-0.09, -1.30), (0.09, -1.30)], fw)
    elif kind == "bell":
        # a drowned bell, its clapper still, the waves over it and bubbles rising
        bell = _curve(lambda t: (0.26 + 0.10 * t + 0.42 * t ** 3.2, -0.70 + 1.12 * t), 0, 1, 40)
        p.line(bell, lw); p.line([(-x, y) for x, y in bell], lw); p.arc(-0.26, -0.96, 0.26, -0.44, 180, 360, lw)
        p.line([(-0.86, 0.42), (0.86, 0.42)], lw); p.line([(-0.72, 0.30), (0.72, 0.30)], fw); p.line([(-0.36, -0.30), (0.36, -0.30)], fw)
        p.ellipse(-0.08, -1.12, 0.08, -0.96, w=fw)
        p.line([(0, -0.44), (0, 0.44)], fw); p.dot(0, 0.54, 0.11)
        for k in range(3):
            y = 0.82 + 0.20 * k; p.line(_curve(lambda t: (-1.10 + 2.2 * t, y + 0.06 * np.sin(np.pi * 7 * t + k)), 0, 1, 60), fw if k else lw)
        for x, y, r in ((0.95, -0.40, 0.07), (1.02, -0.72, 0.05), (0.90, -0.98, 0.04), (-0.98, -0.55, 0.06), (-1.05, -0.86, 0.04)): p.ellipse(x - r, y - r, x + r, y + r, w=fw)
    elif kind == "rod":
        # a measuring rod with a pair of dividers astride it, a star at each point
        p.poly([(-1.20, 0.22), (1.20, 0.22), (1.20, 0.46), (-1.20, 0.46)], lw)
        for k in range(25): x = -1.12 + 2.24 * k / 24; p.line([(x, 0.22), (x, 0.22 + (0.14 if k % 4 == 0 else 0.07))], fw * 0.8)
        p.line([(0, -1.02), (-0.66, 0.92)], lw); p.line([(0, -1.02), (0.66, 0.92)], lw)
        p.ellipse(-0.10, -1.18, 0.10, -0.98, w=fw); p.arc(-0.42, -0.62, 0.42, 0.22, 200, 340, fw)
        for x in (-0.66, 0.66):
            for k in range(4): a = np.deg2rad(45 * k); p.line([(x - 0.13 * np.cos(a), 1.06 - 0.13 * np.sin(a)), (x + 0.13 * np.cos(a), 1.06 + 0.13 * np.sin(a))], fw)
        for k in range(11): a = np.deg2rad(-165 + 15 * k); p.dot(1.30 * np.cos(a), -0.05 + 1.15 * np.sin(a), 0.028)
    elif kind == "lantern":
        # a pierced lantern with a ring handle, its flame watched by an eye in the glass
        p.ellipse(-0.18, -1.24, 0.18, -0.88, w=lw)
        p.poly([(-0.36, -0.88), (0.36, -0.88), (0.54, -0.62), (-0.54, -0.62)], lw)
        p.poly([(-0.50, -0.62), (0.50, -0.62), (0.50, 0.66), (-0.50, 0.66)], lw); p.poly([(-0.38, -0.50), (0.38, -0.50), (0.38, 0.54), (-0.38, 0.54)], fw)
        p.poly([(-0.62, 0.66), (0.62, 0.66), (0.48, 0.88), (-0.48, 0.88)], lw)
        fl = _curve(lambda t: (0.16 * np.sin(np.pi * t), 0.40 - 0.78 * t), 0, 1); p.line(fl, lw * 0.8); p.line([(-x, y) for x, y in fl], lw * 0.8)
        p.dot(0, 0.12, 0.06)
        for k in range(12):
            a = np.deg2rad(k * 30); p.line([(0.80 * np.cos(a), 0.05 + 0.80 * np.sin(a)), (1.10 * np.cos(a), 0.05 + 1.10 * np.sin(a))], fw if k % 3 else lw * 0.7)
    elif kind == "anvil":
        # an anvil on its block, a hammer raised over it, sparks flying
        p.poly([(-1.00, -0.10), (0.62, -0.10), (0.70, 0.08), (0.30, 0.20), (0.24, 0.56), (0.52, 0.80), (-0.56, 0.80), (-0.30, 0.56), (-0.36, 0.20), (-0.70, 0.12)], lw)
        p.line([(-0.62, 0.80), (0.62, 0.80), (0.62, 1.10), (-0.62, 1.10), (-0.62, 0.80)], fw)
        p.line([(0.22, -0.30), (0.92, -1.06)], lw); p.poly([(0.60, -1.30), (1.16, -0.80), (1.00, -0.64), (0.44, -1.14)], lw)
        for k in range(7):
            a = np.deg2rad(-150 + 20 * k); r0, r1 = 0.30, 0.52 + 0.12 * (k % 2)
            p.line([(-0.10 + r0 * np.cos(a), -0.16 + r0 * np.sin(a)), (-0.10 + r1 * np.cos(a), -0.16 + r1 * np.sin(a))], fw)
        for x, y in ((-0.80, -0.70), (-0.44, -0.98), (0.10, -0.92), (-1.0, -0.40)): p.dot(x, y, 0.04)
    elif kind == "lyre":
        # a lyre of four strings between two horns, wings at its foot
        for sx in (-1, 1):
            p.line(_curve(lambda t: (sx * (0.30 + 0.52 * np.sin(np.pi * 0.9 * t) - 0.10 * t), 0.62 - 1.62 * t), 0, 1, 40), lw)
            p.dot(sx * 0.20, -1.04, 0.07)
            for k in range(5): p.line(_curve(lambda t: (sx * (0.40 + 0.18 * k + 0.30 * t), 0.66 + 0.10 * k - 0.30 * t * t), 0, 1, 10), fw)
        p.line([(-0.62, -0.78), (0.62, -0.78)], lw); p.poly([(-0.36, 0.56), (0.36, 0.56), (0.30, 0.80), (-0.30, 0.80)], lw)
        for x in (-0.21, -0.07, 0.07, 0.21): p.line([(x, -0.78), (x, 0.56)], fw)
    elif kind == "arches":
        # three pointed arches receding into the crypt, a lamp hung in the last
        for k, (w_, y_, top) in enumerate(((1.05, 1.10, -1.15), (0.74, 0.86, -0.62), (0.46, 0.66, -0.20))):
            spring = y_ - (y_ - top) * 0.45; R_ = 1.6 * w_
            ang = np.arccos((R_ - w_) / R_)
            left = [(w_ - R_ + R_ * np.cos(a) - 0 , spring - R_ * np.sin(a)) for a in np.linspace(np.pi - np.pi, ang, 30)]
            left = [(-x, y) for x, y in left]
            right = [(-x, y) for x, y in left[::-1]]
            p.line([(-w_, y_)] + left + right + [(w_, y_)], lw if k == 0 else fw)
        p.line([(-1.20, 1.10), (1.20, 1.10)], lw)
        for k in range(1, 3): p.line([(-1.05 + 0.31 * k, 1.10 - 0.12 * k), (1.05 - 0.31 * k, 1.10 - 0.12 * k)], fw)
        p.line([(0, -0.08), (0, 0.10)], fw); p.ellipse(-0.08, 0.10, 0.08, 0.32, w=fw); p.dot(0, 0.21, 0.035)
        for k in range(5): p.dot(-1.30, -0.70 + 0.40 * k, 0.025); p.dot(1.30, -0.70 + 0.40 * k, 0.025)
    elif kind == "sunleaf":
        # a gilded sun whose rays are leaves, a cross of light at its heart
        p.ellipse(-0.46, -0.46, 0.46, 0.46, w=lw); p.ellipse(-0.36, -0.36, 0.36, 0.36, w=fw); p.ellipse(-0.10, -0.10, 0.10, 0.10, w=lw)
        for k in range(4): a = np.deg2rad(45 + 90 * k); p.line([(0.14 * np.cos(a), 0.14 * np.sin(a)), (0.32 * np.cos(a), 0.32 * np.sin(a))], fw)
        for k in range(4): a = np.deg2rad(90 * k); p.line([(0.14 * np.cos(a), 0.14 * np.sin(a)), (0.26 * np.cos(a), 0.26 * np.sin(a))], lw * 0.7)
        for k in range(16):
            a = np.deg2rad(k * 22.5); L_ = 1.20 if k % 2 == 0 else 0.92; ca, sa = np.cos(a), np.sin(a)
            tip = (L_ * ca, L_ * sa); base = (0.52 * ca, 0.52 * sa); n = (-sa * 0.12, ca * 0.12)
            m_ = ((tip[0] + base[0]) / 2, (tip[1] + base[1]) / 2)
            p.line([base, (m_[0] + n[0], m_[1] + n[1]), tip, (m_[0] - n[0], m_[1] - n[1]), base], fw if k % 2 else lw * 0.7); p.line([base, tip], fw * 0.6)
    elif kind == "shackle":
        # an iron manacle sprung open on its hinge, a chain of three links running off it
        p.arc(-0.80, -0.80, 0.80, 0.80, 200, 520, lw); p.arc(-0.62, -0.62, 0.62, 0.62, 200, 520, fw)
        for k in range(10): a = np.deg2rad(205 + 31 * k); p.dot(0.71 * np.cos(a), 0.71 * np.sin(a), 0.035)
        p.ellipse(-0.84, 0.12, -0.60, 0.36, w=lw)                       # hinge
        p.line([(-0.76, 0.30), (-0.30, 1.05), (0.08, 1.12)], lw); p.line([(-0.62, 0.26), (-0.20, 0.92), (0.06, 0.96)], fw)
        p.ellipse(0.04, 0.94, 0.28, 1.16, w=lw)                         # its open jaw
        for k in range(3):
            x = 0.90 + 0.10 * k; y = -0.10 + 0.38 * k
            p.ellipse(x - 0.11, y - 0.22, x + 0.11, y + 0.22, w=lw) if k % 2 == 0 else p.poly([(x - 0.03, y - 0.24), (x + 0.03, y - 0.24), (x + 0.03, y + 0.24), (x - 0.03, y + 0.24)], fw)
        p.line([(0.80, -0.30), (0.90, -0.30)], fw)
    elif kind == "covenant":
        # a scroll held by a wax seal, a quill crossed behind it
        p.line([(-1.05, 0.90), (0.95, -1.05)], lw)
        for t in np.linspace(0.12, 0.62, 7):
            x, y = 0.95 - 2.0 * t, -1.05 + 1.95 * t; p.line([(x, y), (x + 0.24, y + 0.08)], fw); p.line([(x, y), (x - 0.08, y - 0.24)], fw)
        p.poly([(-0.82, -0.52), (0.72, -0.52), (0.72, 0.52), (-0.82, 0.52)], lw)
        p.ellipse(-0.98, -0.62, -0.66, -0.42, w=fw); p.ellipse(0.56, 0.42, 0.88, 0.62, w=fw)
        for y in (-0.30, -0.12, 0.06): p.line([(-0.60, y), (0.50, y)], fw * 0.7)
        p.ellipse(0.08, 0.10, 0.62, 0.64, w=lw); p.dot(0.35, 0.37, 0.12)
        for k in range(8): a = np.deg2rad(k * 45 + 10); p.line([(0.35 + 0.27 * np.cos(a), 0.37 + 0.27 * np.sin(a)), (0.35 + 0.34 * np.cos(a), 0.37 + 0.34 * np.sin(a))], fw)
    elif kind == "shears":
        # crossed blades over a star of cracked glass
        for sx in (-1, 1):
            p.poly([(sx * -0.90, -1.05), (sx * -0.76, -1.10), (sx * 0.40, 0.40), (sx * 0.30, 0.50)], lw)
            p.ellipse(sx * 0.42 - 0.26, 0.48, sx * 0.42 + 0.26, 1.00, w=lw)
        p.dot(0, -0.27, 0.07)
        for k in range(9):
            a = np.deg2rad(k * 40 + 8); r1 = 1.0 + 0.15 * (k % 3)
            pts = [(0.25 * np.cos(a), -0.27 + 0.25 * np.sin(a)), (0.6 * np.cos(a + 0.1), -0.27 + 0.6 * np.sin(a + 0.1)), (r1 * np.cos(a - 0.05), -0.27 + r1 * np.sin(a - 0.05))]
            p.line(pts, fw * 0.8)
    elif kind == "wings":
        # two wings spread from a burning heart
        for sx in (-1, 1):
            for k in range(5):
                r = 0.55 + 0.17 * k
                p.line(_curve(lambda t: (sx * (0.25 + r * np.sin(np.pi * 0.5 * t)), -0.05 - r * 0.7 * np.sin(np.pi * t) + 0.35 * t), 0, 1, 30), lw if k == 4 else fw)
            for k in range(6): x = sx * (0.40 + 0.16 * k); p.line([(x, 0.05 + 0.02 * k), (x + sx * 0.08, 0.44 - 0.03 * k)], fw)
        p.arc(-0.26, -0.12, 0.02, 0.14, 180, 360, lw); p.arc(-0.02, -0.12, 0.26, 0.14, 180, 360, lw)
        p.line([(-0.26, 0.01), (0, 0.36), (0.26, 0.01)], lw)
        p.line(_curve(lambda t: (0.06 * np.sin(np.pi * 2 * t), -0.14 - 0.36 * t), 0, 1), fw)
    elif kind == "dove":
        # a dove descending with an olive branch, rays above it
        p.ellipse(-0.36, -0.20, 0.36, 0.18, w=lw); p.ellipse(-0.06, -0.40, 0.14, -0.20, w=lw); p.line([(0.14, -0.30), (0.26, -0.26)], fw)
        for sx in (-1, 1): p.line(_curve(lambda t: (sx * (0.20 + 0.92 * t), -0.10 - 0.70 * np.sin(np.pi * 0.6 * t)), 0, 1, 30), lw); p.line(_curve(lambda t: (sx * (0.20 + 0.80 * t), 0.02 - 0.40 * np.sin(np.pi * 0.6 * t)), 0, 1, 30), fw)
        p.poly([(-0.30, 0.10), (-0.52, 0.50), (-0.14, 0.20)], fw)
        br = _curve(lambda t: (0.10 + 0.50 * t, 0.10 + 0.70 * t), 0, 1, 20); p.line(br, fw)
        for k in range(1, 6): x, y = br[k * 3]; p.ellipse(x - 0.12, y - 0.04, x + 0.02, y + 0.06, w=fw * 0.8); p.ellipse(x - 0.02, y - 0.02, x + 0.12, y + 0.08, w=fw * 0.8)
        for k in range(9): a = np.deg2rad(-160 + 17.5 * k); p.line([(0.95 * np.cos(a), -0.22 + 0.95 * np.sin(a)), (1.25 * np.cos(a), -0.22 + 1.25 * np.sin(a))], fw)
    elif kind == "pilgrim":
        # a pilgrim's staff with a gourd and a scallop shell, the road to a star
        p.line([(-0.30, 1.20), (0.10, -1.05)], lw); p.line([(0.10, -1.05), (0.20, -1.12)], fw)
        p.ellipse(-0.06, -0.86, 0.22, -0.58, w=fw); p.ellipse(-0.10, -0.58, 0.26, -0.18, w=lw)
        cx_, cy_ = 0.62, 0.30
        p.arc(cx_ - 0.36, cy_ - 0.36, cx_ + 0.36, cy_ + 0.36, 180, 360, lw); p.line([(cx_ - 0.36, cy_), (cx_ + 0.36, cy_)], fw)
        for k in range(7): a = np.deg2rad(-180 + 30 * k); p.line([(cx_, cy_ + 0.12), (cx_ + 0.34 * np.cos(a), cy_ + 0.34 * np.sin(a))], fw * 0.8)
        p.poly([(cx_ - 0.10, cy_), (cx_ + 0.10, cy_), (cx_ + 0.06, cy_ + 0.14), (cx_ - 0.06, cy_ + 0.14)], fw)
        p.line([(-1.10, 1.20), (-0.62, 0.40), (-0.70, -0.40)], fw); p.line([(-0.30, 1.20), (-0.50, 0.40), (-0.66, -0.40)], fw)
        for k in range(4): a = np.deg2rad(45 * k); p.line([(-0.70 - 0.16 * np.cos(a), -0.80 - 0.16 * np.sin(a)), (-0.70 + 0.16 * np.cos(a), -0.80 + 0.16 * np.sin(a))], fw)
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
