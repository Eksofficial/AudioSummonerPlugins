"""Faceplate maps for the Blender build (numpy + Pillow): height in mm for real displacement, and albedo, roughness,
metalness and a micro-normal map, with fingerprints, micro-scratches, edge wear, crevice dirt, tarnish round the
controls and soot. Coordinates in the specs are kit 2x pixels (600 x 2100); the maps are drawn at 4x (1200 x 4200)."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import sart as S, sigils as G

PW, PH = int(os.environ.get("PLATE_W", 600)), 2100          # kit 2x (PLATE_W=900: the wide plate of docs/SANCTUM_RERENDER.md)
CX = PW / 2
Q = 2                       # map scale over 2x
MW, MH = PW * Q, PH * Q
PX = 600 / 38.1             # 2x pixels per mm (a 600 px plate is 1.5 x 5.25 in; a wider plate is wider in mm, the parts keep their scale)

class Canvas:
    def __init__(self): self.im = Image.new("L", (MW, MH), 0); self.d = ImageDraw.Draw(self.im)
    def text(self, s, x, y, size, face, spacing=0.0, angle=0.0):
        f = S.font(face, size * Q)
        if angle == 0:
            ws = [self.d.textlength(c, font=f) for c in s]
            total = sum(ws) + spacing * Q * (len(s) - 1); xx = x * Q - total / 2
            for c, cw in zip(s, ws):
                self.d.text((xx, y * Q), c, font=f, fill=255, anchor="lm"); xx += cw + spacing * Q
        else:
            t = Image.new("L", (int(size * Q * (len(s) + 2)), int(size * Q * 2)), 0); dd = ImageDraw.Draw(t)
            dd.text((t.width / 2, t.height / 2), s, font=f, fill=255, anchor="mm")
            t = t.rotate(angle, resample=Image.BICUBIC, expand=True)
            self.im.paste(255, (int(x * Q - t.width / 2), int(y * Q - t.height / 2)), t)
    def line(self, pts, w): self.d.line([(px * Q, py * Q) for px, py in pts], fill=255, width=max(1, int(round(w * Q))), joint="curve")
    def rect(self, x0, y0, x1, y1, r=0, w=None):
        if w: self.d.rounded_rectangle([x0 * Q, y0 * Q, x1 * Q, y1 * Q], radius=r * Q, outline=255, width=int(w * Q))
        else: self.d.rounded_rectangle([x0 * Q, y0 * Q, x1 * Q, y1 * Q], radius=r * Q, fill=255)
    def disc(self, x, y, r, w=None):
        b = [(x - r) * Q, (y - r) * Q, (x + r) * Q, (y + r) * Q]
        if w: self.d.ellipse(b, outline=255, width=int(w * Q))
        else: self.d.ellipse(b, fill=255)
    def poly(self, pts): self.d.polygon([(px * Q, py * Q) for px, py in pts], fill=255)
    def arr(self): return np.asarray(self.im, np.float32) / 255.0

def arch_mask(x0, x1, ys, ybot, r):
    """A two-centred pointed arch (springline ys, radius r) down to ybot, in 2x px; returns a 4x float mask."""
    yy, xx = np.mgrid[0:MH, 0:MW].astype(np.float32) / Q
    c1, c2 = x0 + r, x1 - r
    inside = (xx >= x0) & (xx <= x1) & (yy <= ybot) & ((yy >= ys) | ((np.hypot(xx - c1, yy - ys) <= r) & (np.hypot(xx - c2, yy - ys) <= r)))
    return S.blur(inside.astype(np.float32), 0.6)

def _sm(a, s): return S.blur(a, s) if s > 0 else a

def fingerprint(rng, shape, cx, cy, r):
    H, W = shape
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    a = rng.r.uniform(0, np.pi); dx, dy = xx - cx, yy - cy
    u = dx * np.cos(a) + dy * np.sin(a); v = (-dx * np.sin(a) + dy * np.cos(a)) * 1.35
    d = np.hypot(u, v) + 4 * np.sin(np.arctan2(v, u) * 2 + rng.r.uniform(0, 6))
    ridges = 0.5 + 0.5 * np.sin(d * 2 * np.pi / (2.2 * Q))
    m = np.clip(1 - np.hypot(u, v) / r, 0, 1) ** 0.6 * np.clip(0.5 + S.blur(rng.r.randn(H, W), 6) * 2, 0, 1)
    return ridges * m

def build(spec, seed=1):
    """Return a dict of 4x maps for one faceplate."""
    rng = S.Rng(seed)
    fam = spec["mat"]; col = np.array(spec["col"], np.float32)
    H, W = MH, MW
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    var = S.fbm(rng, (H, W), (8, 30, 100, 280)).astype(np.float32)
    g = S.blur(rng.r.randn(H, W), 0.8).astype(np.float32)
    h = np.zeros((H, W), np.float32); micro = np.zeros((H, W), np.float32)
    metal = np.zeros((H, W), np.float32); rough = np.full((H, W), 0.5, np.float32); coat = 0.0
    alb = np.ones((H, W, 3), np.float32) * col
    base_metal = np.array(spec.get("under", (0.05, 0.045, 0.04)), np.float32)   # what shows where paint wears
    if fam in ("iron", "blackiron"):
        h += 0.030 * S.fbm(rng, (H, W), (6, 16, 40, 90)); micro += 0.6 * g
        ox = np.clip(S.fbm(rng, (H, W), (20, 60, 160, 400)) * 1.4 - 0.25, 0, 0.55)
        alb = col * (1 + 0.35 * var)[..., None] * (1 - ox[..., None]) + np.array([0.07, 0.035, 0.018]) * ox[..., None]
        metal = 0.85 * (1 - ox); rough = 0.48 + 0.25 * ox + 0.10 * var
        if fam == "blackiron":
            dents = S.blur((rng.r.rand(H, W) > 0.9993).astype(np.float32), 9); h -= 0.05 * dents / (dents.max() + 1e-6)
    elif fam in ("enamel", "lacquer"):
        hammered = spec.get("hammer", False)
        h += (0.035 if hammered else 0.010) * S.fbm(rng, (H, W), (5, 12, 26, 60) if hammered else (10, 30, 80, 200)); micro += 0.35 * g
        alb = col * (1 + 0.18 * var)[..., None]
        rough = (0.42 if fam == "enamel" else 0.30) + 0.10 * var
        coat = 0.0 if fam == "enamel" else 0.7
    elif fam == "bone":
        h += 0.020 * S.fbm(rng, (H, W), (3, 10, 30, 90)); micro += 0.8 * g
        pits = S.blur((rng.r.rand(H, W) > 0.996).astype(np.float32), 1.2); micro -= 6 * pits
        craze = np.abs(S.blur(rng.r.randn(H, W), 22)); craze = np.clip(1 - craze / 0.004, 0, 1) ** 6
        alb = col * (1 + 0.20 * var)[..., None] * (1 - 0.25 * craze[..., None]); micro -= 1.5 * craze
        rough = 0.55 + 0.12 * var + 0.1 * craze
    elif fam == "brass":
        br = S.blur(rng.r.randn(H, W), 30, 0.6); micro += 0.5 * br / (br.std() + 1e-9) + 0.3 * g
        tar = np.clip(S.fbm(rng, (H, W), (15, 50, 150, 400)) * 1.2 + 0.18, 0, 0.6)
        alb = col * (1 + 0.15 * var)[..., None] * (1 - tar[..., None]) + np.array([0.10, 0.075, 0.035]) * (1 + 0.3 * var)[..., None] * tar[..., None]
        metal = np.full((H, W), 1.0, np.float32) - 0.25 * tar; rough = 0.30 + 0.30 * tar + 0.08 * var
    elif fam == "wood":
        warp = S.fbm(rng, (H, W), (40, 120, 300, 600)) * 60
        rings = np.sin((xx + warp) * 0.055 + 3 * S.fbm(rng, (H, W), (16, 40, 80, 160)))
        fine = S.blur(rng.r.randn(H, W), 0.7, 30)
        alb = col * (0.70 + 0.25 * rings + 0.10 * fine / (fine.std() + 1e-9) + 0.12 * var)[..., None]
        h += 0.006 * rings; micro += 0.8 * fine / (fine.std() + 1e-9); rough = 0.38 + 0.12 * var; coat = 0.45
    else:
        raise ValueError(fam)

    # the shared engraving: double border, the signature trim (a gold rule with a cross under the title and one above
    # the maker), title, sub, maker, sigil, labels, scales; recesses; brass inlays
    eng, inl, rec = Canvas(), Canvas(), np.zeros((H, W), np.float32)
    for ins, wd in ((28, 3.0), (39, 1.6)):
        eng.rect(ins, ins, PW - ins, PH - ins, 9, wd)
    for sx, sy in ((60, 60), (PW - 60, 60), (60, PH - 60), (PW - 60, PH - 60)):
        e = eng.im; ImageDraw.Draw(e).ellipse([(sx - 26) * Q, (sy - 26) * Q, (sx + 26) * Q, (sy + 26) * Q], fill=0)
    lab = spec.get("labelfont", "IMFellEnglishSC.ttf")
    ty = spec.get("ty", 128)
    if spec.get("title"):
        tgt = inl if spec.get("titlekind", "inlay") == "inlay" else eng
        tgt.text(spec["title"], spec.get("tx", PW / 2), ty, spec.get("tsize", 62), spec.get("tfont", "CinzelBold.ttf"), spec.get("tspace", 6))
    if spec.get("sub"): eng.text(spec["sub"], PW / 2, spec.get("suby", ty + 52), spec.get("subsize", 19), "SpectralMedium.ttf", 5)
    def trim(y):
        e = 150 + spec.get("trimext", 0)
        inl.line([(CX - e, y), (CX - 18, y)], 2.2); inl.line([(CX + 18, y), (CX + e, y)], 2.2)
        inl.poly([(CX, y - 10), (CX + 10, y), (CX, y + 10), (CX - 10, y)]); inl.line([(CX, y - 16), (CX, y + 16)], 1.6); inl.line([(CX - 28, y), (CX + 28, y)], 1.0)
        for x in (CX - e, CX + e): inl.disc(x, y, 3.2)
    trim(spec.get("trim1", ty + 80)); trim(PH - 185)
    eng.text(spec.get("maker", ""), PW / 2, PH - 140, spec.get("makersize", 17), "SpectralMedium.ttf", 4)
    if spec.get("sigil"):
        k, sx, sy, sz = spec["sigil"]
        m, _ = G.sigil_mask(k, MW, MH, sx * Q, sy * Q, sz * Q, rng)
        (inl if spec.get("sigilkind", "inlay") == "inlay" else eng).im.paste(255, (0, 0), Image.fromarray((np.clip(m, 0, 1) * 255).astype(np.uint8)))
    for t in spec.get("labels", []):
        txt, x, y = t[:3]; size = t[3] if len(t) > 3 else 23; ang = t[4] if len(t) > 4 else 0
        eng.text(txt, x, y, size, lab if size >= 20 else "SpectralMedium.ttf", 1.2 if size >= 20 else 0.6, ang)
    for seg in spec.get("engrave_lines", []): eng.line(seg[0], seg[1])
    for seg in spec.get("inlay_lines", []): inl.line(seg[0], seg[1])
    for d_ in spec.get("inlay_discs", []): inl.disc(*d_)
    for r in spec.get("recess", []):
        c = Canvas(); kind = r[0]
        if kind == "rect": c.rect(*r[1:5], r[5]); depth = r[6]
        elif kind == "disc": c.disc(*r[1:4]); depth = r[4]
        elif kind == "arch":
            m = arch_mask(*r[1:6]); rec = np.minimum(rec, -r[6] * m); continue
        m = S.blur(c.arr(), 1.2 * Q); rec = np.minimum(rec, -depth * np.clip(m * 1.4, 0, 1))
    E, I = eng.arr(), inl.arr()
    I = np.clip(I * (1 - 0.0 * E), 0, 1)
    # heights: engraving is cut 0.14 mm and filled with dark paint, inlay stands 0.06 mm proud with a rounded edge
    h = h - 0.14 * np.clip(S.blur(E, 0.5 * Q) * 1.3, 0, 1) - 0.03 * S.blur(I, 2.5 * Q) + 0.09 * np.clip(S.blur(I, 0.45 * Q) * 1.2, 0, 1) + rec
    # edge roll-off and rounded corners
    rc = 18 * Q
    qx = np.minimum(xx, W - 1 - xx); qy = np.minimum(yy, H - 1 - yy)
    cd = np.where((qx < rc) & (qy < rc), rc - np.hypot(rc - qx, rc - qy), np.minimum(qx, qy))
    inside = (cd > 0.5).astype(np.float32)
    h = h - 0.45 * np.clip(1 - cd / (7 * Q), 0, 1) ** 2
    # wear, dirt, tarnish, fingerprints, scratches
    hb = S.blur(h, 3 * Q)
    cav = np.clip((S.blur(h, 6 * Q) - h) / 0.06, 0, 1)                   # crevices
    convex = np.clip((h - S.blur(h, 4 * Q)) / 0.04, 0, 1)                 # raised edges
    edge = np.clip(1 - cd / (22 * Q), 0, 1)
    wearm = np.clip((convex * 0.8 + edge) * np.clip(S.fbm(rng, (H, W), (3, 9, 27, 60)) * 1.6 + 0.4, 0, 1), 0, 1) * spec.get("wear", 0.7)
    ctl = Canvas()
    for x, y, r in spec.get("ctl", []): ctl.disc(x, y, r + 26, 52)
    ctlring = S.blur(ctl.arr(), 10 * Q)
    tarn = np.clip(ctlring * (0.6 + 0.6 * var), 0, 1) * spec.get("tarnish", 0.8)
    sc = Canvas()
    for _ in range(int(spec.get("scratches", 90))):
        x0, y0 = rng.r.uniform(40, PW - 40), rng.r.uniform(60, PH - 60); L = rng.r.exponential(40) + 6; a = rng.r.normal(0.2, 0.6)
        sc.d.line([(x0 * Q, y0 * Q), ((x0 + L * np.cos(a)) * Q, (y0 + L * np.sin(a)) * Q)], fill=int(rng.r.uniform(90, 255)), width=1)
    scr = sc.arr()
    fp = np.zeros((H, W), np.float32)
    for x, y, r in spec.get("ctl", [])[:7]:
        a = rng.r.uniform(0, 2 * np.pi); d = r + rng.r.uniform(20, 46)
        cx, cy = (x + d * np.cos(a)) * Q, (y + d * np.sin(a)) * Q
        x0, x1, y0, y1 = int(max(cx - 90, 0)), int(min(cx + 90, W)), int(max(cy - 90, 0)), int(min(cy + 90, H))
        fp[y0:y1, x0:x1] = np.maximum(fp[y0:y1, x0:x1], fingerprint(rng, (y1 - y0, x1 - x0), cx - x0, cy - y0, 26 * Q))
    soot = np.clip(S.blur(edge, 30 * Q) * 1.1 + 0.4 * np.clip(S.fbm(rng, (H, W), (40, 120, 300, 600)) + 0.15, 0, 1) * np.clip(1 - cd / (300 * Q), 0, 1) + 0.6 * ctlring * spec.get("handsoot", 0.6), 0, 1)
    # paint and inlay colours
    ink = np.array(spec.get("ink", (0.02, 0.016, 0.012)), np.float32)
    Ef = np.clip(E * 1.3, 0, 1)
    alb = alb * (1 - Ef[..., None]) + ink * (0.8 + 0.4 * var[..., None]) * Ef[..., None]
    rough = rough * (1 - Ef) + 0.75 * Ef
    brass = np.array(spec.get("inlaycol", (0.52, 0.35, 0.12)), np.float32)
    gv = np.clip(0.8 + 0.5 * S.fbm(rng, (H, W), (4, 12, 40, 120)), 0.4, 1.3)
    If = np.clip(I * 1.3, 0, 1)
    alb = alb * (1 - If[..., None]) + brass * gv[..., None] * If[..., None]
    metal = metal * (1 - If) + 1.0 * If; rough = rough * (1 - If) + (0.28 + 0.15 * gv) * If
    if fam in ("enamel", "lacquer", "bone", "wood"):
        chips = np.clip(wearm * 1.6 - 0.6 + 0.3 * S.blur(rng.r.randn(H, W), 2 * Q), 0, 1) * (1 - If)
        alb = alb * (1 - chips[..., None]) + base_metal * (1 + 0.4 * var[..., None]) * chips[..., None]
        metal = np.maximum(metal, 0.9 * chips) if fam != "wood" else metal; rough = rough + 0.15 * chips
        alb = alb * (1 + 0.25 * wearm * (1 - chips))[..., None]
    else:
        alb = alb * (1 + 0.45 * wearm)[..., None]; rough = rough - 0.18 * wearm
    alb = alb * (1 - 0.55 * cav[..., None]); rough = rough + 0.25 * cav
    tcol = np.array(spec.get("tarncol", (0.05, 0.03, 0.015)), np.float32)
    alb = alb * (1 - 0.45 * tarn[..., None]) + tcol * 0.45 * tarn[..., None]; rough = rough + 0.12 * tarn
    rough = rough - 0.22 * fp - 0.25 * scr
    alb = alb * (1 + 0.35 * scr * (metal > 0.5))[..., None]
    alb = alb * (1 - 0.30 * soot[..., None] * spec.get("grime", 1.0))
    micro = micro - 1.2 * scr + 0.6 * fp
    # micro normal map (tangent space)
    mh = S.blur(micro, 0.6) * 0.02
    gy, gx = np.gradient(mh)
    nz = 1 / np.sqrt(1 + gx * gx + gy * gy)
    nrm = np.dstack([0.5 - 0.5 * gx * nz, 0.5 + 0.5 * gy * nz, 0.5 + 0.5 * nz]).astype(np.float32)
    return dict(height=h.astype(np.float32), albedo=np.clip(alb, 0, 1).astype(np.float32), rough=np.clip(rough, 0.05, 1).astype(np.float32),
                metal=np.clip(metal, 0, 1).astype(np.float32), normal=nrm, soot=soot.astype(np.float32), inside=inside, coat=coat,
                engrave=E, inlay=I)
