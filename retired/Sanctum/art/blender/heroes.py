"""Hero pieces for the fifteen faceplates after the first six. Kit 2x px in, millimetres in Blender (1 BU = 1 mm).
Anything that moves with a reading is named needle* so the exporter keeps it off the plate and renders it frame by frame."""
import bpy, math
import numpy as np
from PIL import Image, ImageDraw
import bparts as P, sart as S, sigils as G
import scene as SC
from scene import MAT, emissive, at, ang, lit_of, grid, join, lamp, arch_pts
mm, L = P.mm, P.L
from specs6 import pt

def V2(x, y): return mm(x, y)
def poly_mm(pts): return [mm(*p) for p in pts]

# ---------------- a dial face drawn on any shape ----------------
def face_image(c, region, n=1024):
    """Ink, numerals and a red zone round the needle's pivot, on aged paper or enamel. region is kit px (x0, y0, x1, y1)."""
    F = c["dial"]; X0, Y0, X1, Y1 = region
    W_ = n; H_ = max(8, int(round(n * (Y1 - Y0) / (X1 - X0)))); k = W_ / (X1 - X0)
    tp = lambda x, y: ((x - X0) * k, (y - Y0) * k)
    rng = S.Rng(F.get("seed", 11))
    base = np.array(F.get("base", (0.62, 0.53, 0.37)))
    v = S.fbm(rng, (H_, W_), (6, 20, 60, 150))
    yy, xx = np.mgrid[0:H_, 0:W_]; cx_, cy_ = tp((X0 + X1) / 2, (Y0 + Y1) / 2)
    rr = np.hypot(xx - cx_, yy - cy_) / (0.5 * max(W_, H_))
    img = base * (1 + F.get("var", 0.15) * v)[..., None] * (1 - 0.45 * np.clip(rr - 0.55, 0, 1)[..., None] ** 1.2)
    ink = Image.new("L", (W_, H_), 0); d = ImageDraw.Draw(ink); red = Image.new("L", (W_, H_), 0); dr = ImageDraw.Draw(red)
    px_, py_ = tp(*c["pivot"]); Rs = F["rs"] * k; a0, a1 = c.get("a0", -42), c.get("a1", 42)
    lo, hi, curve = F.get("lo", 0), F.get("hi", 20), F.get("curve", 1)
    def A(val):
        t = (math.log1p(val - lo) / math.log1p(hi - lo)) if curve else (val - lo) / (hi - lo)
        return a0 + (a1 - a0) * t
    def P2(R_, a): t = math.radians(a); return (px_ + R_ * math.sin(t), py_ - R_ * math.cos(t))
    box = lambda R_: [px_ - R_, py_ - R_, px_ + R_, py_ + R_]
    d.arc(box(Rs), min(a0, a1) - 90, max(a0, a1) - 90, fill=255, width=max(1, int(2.2 * k)))
    if F.get("red") is not None:
        ra, rb = sorted((A(F["red"]), A(hi)))
        dr.arc(box(Rs + 8 * k), ra - 90, rb - 90, fill=255, width=int(9 * k))
    tick_out = F.get("out", 1)
    for val in F.get("minor", []):
        l = 9 * k; d.line([P2(Rs, A(val)), P2(Rs + tick_out * l, A(val))], fill=255, width=max(1, int(1.4 * k)))
    fn = S.font(F.get("numfont", "SpectralMedium.ttf"), F.get("numsize", 21) * k)
    for val, t in F.get("marks", []):
        l = 18 * k; d.line([P2(Rs, A(val)), P2(Rs + tick_out * l, A(val))], fill=255, width=max(1, int(2.6 * k)))
        if t: d.text(P2(Rs + tick_out * F.get("numr", 30) * k, A(val)), t, font=fn, fill=255, anchor="mm")
    for t in F.get("texts", []):
        txt, x, y, size = t[:4]; font = t[4] if len(t) > 4 else ("IMFellEnglishSC.ttf" if size >= 22 else "SpectralMedium.ttf")
        d.text(tp(x, y), txt, font=S.font(font, size * k), fill=255, anchor="mm")
    if F.get("sigil"):
        sk, sx, sy, ss = F["sigil"]
        m, _ = G.sigil_mask(sk, W_, H_, tp(sx, sy)[0], tp(sx, sy)[1], ss * k, rng)
        ink.paste(255, (0, 0), Image.fromarray((np.clip(m, 0, 1) * 160).astype(np.uint8)))
    I = S.blur(np.asarray(ink, np.float32) / 255, 0.6); Rr = S.blur(np.asarray(red, np.float32) / 255, 0.6)
    inkc = np.array(F.get("ink", (0.02, 0.015, 0.01))); redc = np.array(F.get("redc", (0.30, 0.02, 0.012)))
    img = img * (1 - 0.9 * I[..., None]) + inkc * 0.9 * I[..., None]
    img = img * (1 - 0.85 * Rr[..., None]) + redc * 0.85 * Rr[..., None]
    img = img * (1 - F.get("fox", 0.25) * np.clip(S.fbm(rng, (H_, W_), (30, 90, 200, 400)) + 0.1, 0, 1))[..., None]
    return np.dstack([np.clip(img, 0, 1), np.ones((H_, W_))])

def face_mesh(name, outline_kit, region, img, z, emit=0.9):
    """A flat face filling a kit-px outline (a fan of triangles from its centroid), UVs from region."""
    X0, Y0, X1, Y1 = region; pts = np.asarray(outline_kit, np.float32); c = pts.mean(0)
    allp = np.vstack([c[None], pts]); V = np.array([[*mm(x, y), z] for x, y in allp], np.float32)
    n = len(pts); F_ = np.array([[0, 1 + i, 1 + (i + 1) % n] for i in range(n)], np.int32)
    uv = np.stack([(allp[:, 0] - X0) / (X1 - X0), 1 - (allp[:, 1] - Y0) / (Y1 - Y0)], -1)
    return P.mesh_obj(name, V, F_, P.image_mat(name, img, rough=0.7, emit=emit), False, uv)

def circle_pts(x, y, r, n=128, a0=0, a1=360):
    return [pt(x, y, r, a) for a in np.linspace(a0, a1, n, endpoint=(a1 - a0) < 360)]

def needle(c, z=-0.55, color="black", tip=(0.35, 0.02, 0.01), width=2.6):
    nl = L(c["nl"]); n1 = P.box("needle_a", L(width), nl * 0.8, 0.12, (0, nl * 0.4, 0), MAT(color), 0.02)
    n2 = P.box("needle_b", L(width * 0.8), nl * 0.2, 0.12, (0, nl * 0.9, 0), emissive("ntip", (0.6, 0.02, 0.01), 0.0, tip, False), 0.02)
    nd = join([n1, n2], "needle_" + c.get("id", "m")); at(nd, *c["pivot"], z, ang(c.get("a0", -42) + (c.get("a1", 42) - c.get("a0", -42)) * c.get("v", 0.4)))
    return nd

def meter(c):
    """Every needle meter after the Penitent's Scale: a face of any shape, a bezel by style, a needle, glass."""
    st = c.get("style", "brass"); zf = c.get("zf", -1.15)
    if c.get("shape", "circle") == "circle":
        x, y, Rf, R = c["x"], c["y"], c["face"], c["r"]
        region = (x - Rf, y - Rf, x + Rf, y + Rf); outline = circle_pts(x, y, Rf + 1, 192)
    elif c["shape"] == "rect":
        x0, y0, x1, y1 = c["rect"]; region = (x0, y0, x1, y1)
        outline = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    else:   # a fan from the pivot
        px_, py_ = c["pivot"]; r0, r1, b0, b1 = c["fan"]
        outline = circle_pts(px_, py_, r1, 64, b0, b1) + circle_pts(px_, py_, r0, 24, b1, b0)
        xs, ys = zip(*outline); region = (min(xs) - 2, min(ys) - 2, max(xs) + 2, max(ys) + 2)
    face_mesh("face_" + c.get("id", "m"), outline, region, face_image(c, region), zf, c.get("emit", 0.9))
    if st in ("brass", "porthole", "bone"):
        x, y, Rf, R = c["x"], c["y"], L(c["face"]), L(c["r"])
        mat = {"brass": "brass", "porthole": "brass_dark", "bone": "bone"}[st]
        prof = [(Rf - 0.3, -1.25), (Rf, 0.4), (Rf + 0.15 * (R - Rf), 1.5), (Rf + 0.6 * (R - Rf), 1.9), (R * 0.97, 1.4), (R, 0.7), (R * 1.01, 0)]
        if st == "porthole": prof = [(Rf - 0.3, -1.25), (Rf, 1.0), (Rf + 0.1 * (R - Rf), 2.6), (Rf + 0.5 * (R - Rf), 3.1), (R * 0.97, 2.4), (R, 1.0), (R * 1.01, 0)]
        bez = P.lathe("bezel", prof, 360, MAT(mat)); P.bevel(bez, 0.06); at(bez, x, y)
        nb = c.get("bolts", 8)
        for i in range(nb):
            a = 180 / nb + 360 / nb * i; bx, by = pt(x, y, (c["face"] + c["r"]) / 2 + 4, a)
            if st == "porthole":
                h = P.lathe("bolt", [(0, 4.3), (L(9), 4.1), (L(13), 3.3), (L(13), 2.6)], 6, MAT("iron")); at(h, bx, by, 0, np.random.RandomState(i).uniform(0, 1))
                P.bevel(h, 0.05)
            else:
                at(P.lathe("bs", [(0, 2.25), (L(5), 2.1), (L(7), 1.6)], 32, MAT("brass_dark")), bx, by)
        glass_out = circle_pts(x, y, c["face"] + 1, 192)
    elif st == "shackle":     # a forged iron ring with a hinge and an open pin
        x, y, Rf, R = c["x"], c["y"], c["face"], c["r"]; rm = L((Rf + R) / 2); rt = L((R - Rf) / 2)
        bpy.ops.mesh.primitive_torus_add(major_radius=rm, minor_radius=rt, major_segments=160, minor_segments=28)
        t = bpy.context.object; t.name = "ring"; t.scale = (1, 1, 0.55); t.data.materials.append(MAT("blackiron"))
        cx, cy = mm(x, y); t.location = (cx, cy, rt * 0.4)
        me = t.data
        rs = np.random.RandomState(5)
        for v_ in me.vertices:     # hammered
            v_.co *= 1 + 0.012 * math.sin(v_.co.x * 3.1 + rs.rand()) * math.cos(v_.co.y * 2.7)
        for a in (205, 230):
            hx, hy = pt(x, y, (Rf + R) / 2, a)
            k_ = P.lathe("knuckle", [(0, rt * 2.0), (rt * 0.9, rt * 1.9), (rt * 1.15, rt * 1.0), (rt * 1.15, 0)], 48, MAT("iron")); P.bevel(k_, 0.05); at(k_, hx, hy)
        px1, py1 = pt(x, y, R + 24, 140); px2, py2 = pt(x, y, R + 70, 152)
        pin = P.box("pin", L(16), L(math.hypot(px2 - px1, py2 - py1)), L(16), (0, 0, rt * 0.9), MAT("iron"), 0.25); at(pin, (px1 + px2) / 2, (py1 + py2) / 2, rt * 0.9, ang(math.degrees(math.atan2(px2 - px1, -(py2 - py1)))))
        at(P.bevel(P.lathe("pinhead", [(0, rt * 2.2), (L(14), rt * 2.1), (L(18), rt * 1.4), (L(18), 0)], 6, MAT("iron")), 0.05), px2, py2)
        glass_out = circle_pts(x, y, Rf + 1, 192)
    elif st == "rect":        # a brass picture frame with rosettes at the corners
        x0, y0, x1, y1 = c["rect"]; b = c.get("border", 26)
        o_ = poly_mm([(x0 - b, y0 - b), (x1 + b, y0 - b), (x1 + b, y1 + b), (x0 - b, y1 + b)]); i_ = poly_mm([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
        P.curve_outline("frame", [o_, i_], 2.6, MAT("brass"), bev=0.45)
        P.curve_outline("bead", [poly_mm([(x0 - b + 7, y0 - b + 7), (x1 + b - 7, y0 - b + 7), (x1 + b - 7, y1 + b - 7), (x0 - b + 7, y1 + b - 7)]),
                                 poly_mm([(x0 - 5, y0 - 5), (x1 + 5, y0 - 5), (x1 + 5, y1 + 5), (x0 - 5, y1 + 5)])], 0.5, MAT("brass_dark"), bev=0.2, z=2.6)
        for rx, ry in ((x0 - b / 2, y0 - b / 2), (x1 + b / 2, y0 - b / 2), (x0 - b / 2, y1 + b / 2), (x1 + b / 2, y1 + b / 2)):
            ro = P.lathe("rosette", [(0, 3.8), (L(6), 3.7), (L(10), 3.3), (L(15), 3.0), (L(17), 2.5)], 128, MAT("brass_bright"), mod=lambda th, r, z: 0.08 * r * np.cos(th * 8) * (r > L(9)))
            P.bevel(ro, 0.04); at(ro, rx, ry)
        glass_out = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    elif st == "fan":         # a wing: an iron frame round a fan-shaped face, feathered rivets along its edge
        px_, py_ = c["pivot"]; r0, r1, b0, b1 = c["fan"]; s = 1 if b1 > b0 else -1
        o_ = circle_pts(px_, py_, r1 + 22, 80, b0 - s * 6, b1 + s * 6) + circle_pts(px_, py_, max(r0 - 22, 4), 24, b1 + s * 6, b0 - s * 6)
        i_ = circle_pts(px_, py_, r1, 80, b0, b1) + circle_pts(px_, py_, r0, 24, b1, b0)
        if s < 0: o_, i_ = o_[::-1], i_[::-1]
        P.curve_outline("wingframe", [poly_mm(o_), poly_mm(i_)], 2.4, MAT(c.get("framemat", "blackiron")), bev=0.4)
        for a in np.linspace(b0, b1, 9):
            at(P.lathe("rv", [(0, 2.95), (L(4.5), 2.85), (L(7), 2.4)], 24, MAT("brass_dark")), *pt(px_, py_, r1 + 11, a))
        glass_out = i_
    if c.get("glass", True):
        if c.get("shape", "circle") == "circle":
            Rf = L(c["face"]); gl = P.lathe("glass", [(0, 0.9), (0.6 * Rf, 0.75), (Rf + 0.2, 0.35), (Rf + 0.2, 0.2)], 256, P.glass_mat("vuglass", rough=0.03)); at(gl, c["x"], c["y"])
        else:
            pts = np.asarray(glass_out, np.float32); cc = pts.mean(0); allp = np.vstack([cc[None], pts])
            V = np.array([[*mm(x, y), 0.6] for x, y in allp], np.float32); n = len(pts)
            P.mesh_obj("glass", V, np.array([[0, 1 + i, 1 + (i + 1) % n] for i in range(n)]), P.glass_mat("vuglass", rough=0.03), False)
    needle(c, c.get("nz", -0.55), c.get("ncol", "black"), width=c.get("nw", 2.6))
    pr = c.get("pcap", 14)
    if pr: at(P.lathe("pcap", [(0, -0.1), (L(pr * 0.75), -0.2), (L(pr), -0.8), (L(pr), -1.15)], 64, MAT(c.get("pcapmat", "black"))), *c["pivot"], zf + 1.15)

# ---------------- Veil: the shroud behind a slit window ----------------
def shroud(c):
    x0, x1, ys, ybot = c["x0"], c["x1"], c["ys"], c["ybot"]; r = (x1 - x0) / 2
    win = [(x0, ybot)] + [pt((x0 + x1) / 2, ys, r, a) for a in np.linspace(-90, 90, 40)] + [(x1, ybot)]
    win = [win[0]] + [(p[0], p[1]) for p in win[1:-1]] + [win[-1]]
    fw = c.get("fw", 30)
    outer = [(x0 - fw, ybot + fw)] + [pt((x0 + x1) / 2, ys, r + fw, a) for a in np.linspace(-90, 90, 40)] + [(x1 + fw, ybot + fw)]
    P.curve_outline("frame", [poly_mm(outer), poly_mm(win[::-1])], 3.2, MAT("blackiron"), bev=0.5)
    for a in np.linspace(-80, 80, 7):
        at(P.lathe("rv", [(0, 3.75), (L(5), 3.65), (L(8), 3.2)], 24, MAT("brass")), *pt((x0 + x1) / 2, ys, r + fw / 2, a))
    for yy in np.linspace(ys + 30, ybot - 10, 6):
        for xx in (x0 - fw / 2, x1 + fw / 2): at(P.lathe("rv", [(0, 3.75), (L(5), 3.65), (L(8), 3.2)], 24, MAT("brass")), xx, yy)
    # the ghost light deep behind, then the velvet drape parted down the middle
    X0, X1, Y0, Y1 = x0 - 4, x1 + 4, ys - r - 4, ybot + 4
    lit = lit_of(c)
    (a0, b0), (a1, b1) = mm(X0, Y1), mm(X1, Y0)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, -4.8)); gp = bpy.context.object; gp.name = "ghostlight"
    gp.scale = (a1 - a0, b1 - b0, 1); gp.data.materials.append(emissive("ghost", (0.55, 0.68, 1.0), 2.2 * lit, (0.012, 0.014, 0.02), False))
    n = 260; ny = int(n * (Y1 - Y0) / (X1 - X0))
    yy, xx = np.mgrid[0:ny, 0:n].astype(np.float32); u = xx / (n - 1); v = yy / (ny - 1)
    gap = 0.03 + 0.10 * np.clip((v - 0.25) / 0.75, 0, 1) ** 1.4            # the curtains part toward the sill
    side = np.where(u < 0.5, (0.5 - gap - u) / (0.5 - gap), (u - 0.5 - gap) / (0.5 - gap))
    keep = side > 0
    rng = S.Rng(4)
    folds = 0.55 * np.sin(u * 2 * np.pi * 7 + 0.8 * np.sin(v * 5)) + 0.25 * np.sin(u * 2 * np.pi * 17 + v * 3)
    Z = -3.2 + 0.75 * folds * (0.4 + 0.6 * v) + 0.25 * S.fbm(rng, (ny, n), (8, 20, 50, 100)) - 0.5 * np.clip(1 - side * 6, 0, 1)
    (gx0, gy0), (gx1, gy1) = mm(X0, Y1), mm(X1, Y0)
    ins = keep & (((xx / (n - 1) * (X1 - X0) + X0 - (x0 + x1) / 2) ** 2 + (yy / (ny - 1) * (Y1 - Y0) + Y0 - ys) ** 2 < (r + 3) ** 2) | (yy / (ny - 1) * (Y1 - Y0) + Y0 > ys))
    grid("veil", gx0, gx1, gy0, gy1, Z, ins, MAT("velvet_plum"))
    # brass shutters, top and bottom, half drawn
    sh = c.get("shutters")
    if sh:
        for y_a, y_b in sh:
            P.curve_outline("shutter", [poly_mm([(x0 - 6, y_a), (x1 + 6, y_a), (x1 + 6, y_b), (x0 - 6, y_b)])], 0.8, MAT("brass_dark"), bev=0.2, z=-0.9)
            for k in range(1, 4):
                yk = y_a + (y_b - y_a) * k / 4
                P.box("louvre", L(x1 - x0 - 4), L(3), 0.3, (*mm((x0 + x1) / 2, yk), 0.0), MAT("brass"), 0.08)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, 2.0)); gl = bpy.context.object; gl.name = "glass"
    gl.scale = (a1 - a0, b1 - b0, 1); gl.data.materials.append(P.glass_mat("pane", (0.9, 0.9, 0.95), 0.05))

# ---------------- Hush: a pierced confessional grille ----------------
def grille(c):
    x, y, R = c["x"], c["y"], c["r"]; Ri = R - c.get("rim", 30)
    ring = P.lathe("rim", [(L(Ri) - 0.2, -0.6), (L(Ri), 1.8), (L(Ri + 8), 2.6), (L(R - 8), 2.6), (L(R), 1.6), (L(R) + 0.05, 0)], 360, MAT("brass"),
                   mod=lambda th, r, z: 0.05 * np.cos(th * 48) * (z > 2.4))
    P.bevel(ring, 0.05); at(ring, x, y)
    lit = lit_of(c)
    (a0, b0), (a1, b1) = mm(x - Ri, y + Ri), mm(x + Ri, y - Ri)
    bpy.ops.mesh.primitive_circle_add(vertices=128, radius=L(Ri), fill_type="NGON", location=((a0 + a1) / 2, (b0 + b1) / 2, -2.4)); bk = bpy.context.object; bk.name = "lightbox"
    bk.data.materials.append(emissive("confess", (1.0, 0.55, 0.22), 1.5 * lit, (0.03, 0.018, 0.01), False))
    sp = c.get("pitch", 34)
    for a, z in ((45, -0.6), (-45, 0.0)):
        n1 = (math.cos(math.radians(a)), math.sin(math.radians(a)))
        for k in range(-12, 13):
            d = (k + 0.5) * sp
            if abs(d) > Ri - 8: continue
            h = math.sqrt(Ri ** 2 - d ** 2)
            b = P.box("bar", L(7), L(2 * h), L(7), (0, 0, 0), MAT("brass_dark"), 0.15)
            at(b, x + d * n1[0], y + d * n1[1], z, ang(a))
    n1 = (math.cos(math.radians(45)), math.sin(math.radians(45))); n2 = (math.cos(math.radians(-45)), math.sin(math.radians(-45)))
    for i in range(-12, 13):
        for j in range(-12, 13):
            d1, d2 = (i + 0.5) * sp, (j + 0.5) * sp
            px_, py_ = x + d1 * n1[0] + d2 * n2[0], y + d1 * n1[1] + d2 * n2[1]
            if (px_ - x) ** 2 + (py_ - y) ** 2 < (Ri - 12) ** 2:
                at(P.lathe("rv", [(0, 1.05), (L(4), 0.95), (L(6), 0.5)], 16, MAT("brass")), px_, py_)
    boss = P.lathe("boss", [(0, 2.4), (L(14), 2.3), (L(22), 1.6), (L(26), 0.6)], 96, MAT("brass_bright")); P.bevel(boss, 0.04); at(boss, x, y)

# ---------------- Measure: a measuring rod with a brass rider ----------------
def rod_image(c, n=2048):
    x0, x1, h = c["x0"], c["x1"], c["h"]; W_ = n; H_ = int(n * h / (x1 - x0)); k = W_ / (x1 - x0)
    rng = S.Rng(21); base = np.array((0.60, 0.53, 0.40))
    v = S.fbm(rng, (H_, W_), (4, 14, 40, 120)); img = base * (1 + 0.18 * v)[..., None]
    grain = S.blur(rng.r.randn(H_, W_), 0.7, 40); img = img * (1 + 0.05 * grain / (grain.std() + 1e-9))[..., None]
    ink = Image.new("L", (W_, H_), 0); d = ImageDraw.Draw(ink); red = Image.new("L", (W_, H_), 0); dr = ImageDraw.Draw(red)
    lo, hi = c["lo"], c["hi"]; m0, m1 = c["m0"], c["m1"]
    X = lambda val: (m0 + (m1 - m0) * (val - lo) / (hi - lo) - x0) * k
    f = S.font("SpectralMedium.ttf", c.get("fs", 18) * k)           # numerals, kit px
    for val in np.arange(lo, hi + 0.01, 1):
        big = val % 6 == 0; mid = val % 2 == 0
        l = (h * 0.42 if big else h * 0.28 if mid else h * 0.18) * k
        d.line([(X(val), 0), (X(val), l)], fill=255, width=max(1, int((2.4 if big else 1.4) * k)))
        if big: d.text((X(val), h * 0.66 * k), f"{int(val)}", font=f, fill=255, anchor="mm")
    for val in c.get("targets", []):
        d.polygon([(X(val) - 7 * k, H_ - 1), (X(val) + 7 * k, H_ - 1), (X(val), H_ - 12 * k)], fill=255)
    dr.rectangle([X(c.get("red", -9)), 0, X(hi), 6 * k], fill=255)
    fu = c.get("fsu", 14); d.text((W_ - (30 + fu - 14) * k, h * 0.66 * k), "LU", font=S.font("SpectralMedium.ttf", fu * k), fill=255, anchor="mm")
    I = S.blur(np.asarray(ink, np.float32) / 255, 0.6); Rr = S.blur(np.asarray(red, np.float32) / 255, 0.6)
    img = img * (1 - 0.9 * I[..., None]) + 0.02 * I[..., None]
    img = img * (1 - 0.85 * Rr[..., None]) + np.array([0.30, 0.02, 0.012]) * 0.85 * Rr[..., None]
    return np.dstack([np.clip(img, 0, 1), np.ones((H_, W_))])

def rod(c):
    x0, x1, y, h = c["x0"], c["x1"], c["y"], c["h"]
    (a0, b0), (a1, b1) = mm(x0, y + h / 2), mm(x1, y - h / 2)
    top = P.box("rodbody", a1 - a0, b1 - b0, 1.6, ((a0 + a1) / 2, (b0 + b1) / 2, 0.8), MAT("bone"), 0.3)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, 1.62)); sc_ = bpy.context.object; sc_.name = "rodscale"
    sc_.scale = (a1 - a0 - 0.4, b1 - b0 - 0.4, 1); sc_.data.materials.append(P.image_mat("rodscale", rod_image(c), rough=0.55))
    for xe in (x0 - 18, x1 + 18):     # iron end brackets
        b = P.box("bracket", L(40), L(h + 40), 2.6, (*mm(xe, y), 1.3), MAT("blackiron"), 0.35)
        for yy in (y - h / 2 - 8, y + h / 2 + 8): at(P.lathe("rv", [(0, 3.05), (L(5), 2.95), (L(7.5), 2.5)], 24, MAT("brass")), xe, yy)
    # the rider: a brass saddle with a pointer and a little window over the scale
    cw, chh = c.get("cw", 46), h + 34
    sad = P.box("needle_saddle", L(cw), L(chh), 1.2, (0, 0, 2.4), MAT("brass"), 0.3)
    ptr = P.curve_outline("needle_ptr", [[(-L(9), -L(chh / 2)), (L(9), -L(chh / 2)), (0, -L(chh / 2 + 16))]], 1.0, MAT("brass_bright"), bev=0.15, z=2.0)
    win = P.box("needle_line", L(2.4), L(h - 6), 0.2, (0, 0, 3.1), MAT("black"), 0.02)
    knob_ = P.lathe("needle_thumb", [(0, 4.6), (L(10), 4.5), (L(13), 3.6), (L(13), 2.8)], 48, MAT("bakelite"), loc=(0, L(chh / 2 - 12), 0))
    o = join([sad, ptr, win, knob_], "needle_rider"); at(o, c["m0"] + (c["m1"] - c["m0"]) * c.get("v", 0.6), y)

# ---------------- Vigil: a pierced lantern hung on a chain ----------------
def lantern(c):
    x, ytop, w, h = c["x"], c["y"], c["w"], c["h"]; lit = lit_of(c)
    yb = ytop + h; cap_h = c.get("cap", 90)
    # hook and chain links down from the trim
    for i, yy in enumerate(np.arange(c["hook"], ytop - cap_h - 14, 30)):
        bpy.ops.mesh.primitive_torus_add(major_radius=L(11), minor_radius=L(3.4), major_segments=40, minor_segments=12)
        t = bpy.context.object; t.scale = (0.7, 1.3, 1); t.data.materials.append(MAT("iron"))
        cx, cy = mm(x, yy)
        if i % 2: t.rotation_euler[1] = math.pi / 2; t.location = (cx, cy, L(11) * 0.75)
        else: t.location = (cx, cy, L(3.4))
    ring = P.lathe("ring", [(L(14), 0), (L(18), 1.6), (L(22), 0)], 48, MAT("iron")); at(ring, x, ytop - cap_h - 10)
    # pyramid cap (a four-sided lathe seen from the front reads as a gable): outlines extruded
    cap = [(x - w / 2 - 18, ytop), (x + w / 2 + 18, ytop), (x + 22, ytop - cap_h), (x - 22, ytop - cap_h)]
    P.curve_outline("cap", [poly_mm(cap)], 4.2, MAT("blackiron"), bev=0.6)
    for k in range(-2, 3):
        px_ = x + k * (w / 6); at(P.box("vent", L(6), L(cap_h * 0.45), 0.4, (0, 0, 4.4), MAT("black"), 0.05), px_ * 0.85 + x * 0.15, ytop - cap_h * 0.42)
    # the case: four bars and two bands round three glass lights, a candle burning inside
    fw_ = 16
    o_ = poly_mm([(x - w / 2, ytop), (x + w / 2, ytop), (x + w / 2, yb), (x - w / 2, yb)])
    holes = [poly_mm([(x - w / 2 + fw_, ytop + fw_), (x + w / 2 - fw_, ytop + fw_), (x + w / 2 - fw_, yb - fw_), (x - w / 2 + fw_, yb - fw_)])]
    P.curve_outline("case", [o_] + holes, 3.6, MAT("blackiron"), bev=0.45)
    for xx in (x - w / 6, x + w / 6): P.box("mullion", L(7), L(h - 2 * fw_), 1.6, (*mm(xx, ytop + h / 2), 2.6), MAT("iron"), 0.2)
    base = [(x - w / 2 - 14, yb), (x + w / 2 + 14, yb), (x + w / 2 - 6, yb + 34), (x - w / 2 + 6, yb + 34)]
    P.curve_outline("foot", [poly_mm(base)], 4.0, MAT("blackiron"), bev=0.5)
    at(P.lathe("finial", [(0, 4.2), (L(10), 4.0), (L(14), 2.6), (L(8), 0)], 32, MAT("brass")), x, yb + 52)
    for xx, yy in ((x - w / 2 + 8, ytop + 8), (x + w / 2 - 8, ytop + 8), (x - w / 2 + 8, yb - 8), (x + w / 2 - 8, yb - 8)):
        at(P.lathe("rv", [(0, 4.15), (L(4), 4.05), (L(6), 3.6)], 24, MAT("brass")), xx, yy)
    (a0, b0), (a1, b1) = mm(x - w / 2 + fw_, yb - fw_), mm(x + w / 2 - fw_, ytop + fw_)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, -0.4)); bk = bpy.context.object; bk.name = "lanternback"
    bk.scale = (a1 - a0, b1 - b0, 1); bk.data.materials.append(emissive("lanternlight", (1.0, 0.55, 0.2), 0.9 * lit, (0.035, 0.022, 0.012), False))
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, 2.4)); gl = bpy.context.object; gl.name = "glass"
    gl.scale = (a1 - a0, b1 - b0, 1); gl.data.materials.append(P.glass_mat("horn", (0.95, 0.85, 0.65), 0.18))
    cr = L(c.get("cw", 22) / 2); ch_ = L(c.get("ch", 120)); cy0 = yb - fw_ - 6
    prof = [(0, ch_ + 0.05)] + [(cr * (0.55 + 0.45 * t), ch_ - 0.12 * cr * t ** 3) for t in np.linspace(0, 1, 6)[1:]] + [(cr, 0.0)]
    cyl = P.lathe("candle", prof, 64, MAT("wax_candle")); cyl.rotation_euler[0] = -math.pi / 2; cyl.location = (*mm(x, cy0), 0.3 - cr * 0.3)
    if lit > 0:
        wx, wy = mm(x, cy0 - c.get("ch", 120)); fl = L(44)
        prof = [(0, fl), (0.10 * cr, fl * 0.85), (0.32 * cr, fl * 0.55), (0.42 * cr, fl * 0.30), (0.34 * cr, fl * 0.1), (0.0, 0.0)]
        f = P.lathe("flame", prof, 48, emissive("flame", (1.0, 0.50, 0.14), 18 * lit, (0.6, 0.3, 0.1), False)); f.rotation_euler[0] = -math.pi / 2; f.location = (wx, wy + L(4), 0.6)
        pl = bpy.data.lights.new("cl", "POINT"); pl.energy = 700 * lit; pl.color = (1.0, 0.55, 0.2); pl.shadow_soft_size = 0.6
        po = bpy.data.objects.new("cl", pl); po.location = (wx, wy + fl * 0.4, 1.2); bpy.context.scene.collection.objects.link(po)

# ---------------- Strike: an anvil, and the hammer over it ----------------
def anvil(c):
    x, y, s = c["x"], c["y"], c.get("s", 1.0)
    A = [(-200, -40), (110, -40), (150, -20), (180, 0), (60, 10), (40, 30), (40, 90), (90, 130), (-110, 130), (-60, 90), (-60, 30), (-90, 12), (-170, -6)]
    A = [(x + s * px_, y + s * py_) for px_, py_ in A]
    P.curve_outline("anvil", [poly_mm(A)], 5.0, MAT("blackiron"), bev=0.8)
    blk = [(x - 150 * s, y + 130 * s), (x + 130 * s, y + 130 * s), (x + 145 * s, y + 250 * s), (x - 165 * s, y + 250 * s)]
    P.curve_outline("block", [poly_mm(blk)], 3.2, MAT("iron"), bev=0.6)
    for xx in (x - 120 * s, x + 100 * s): at(P.bevel(P.box("band", L(18), L(130 * s), 3.6, (0, 0, 1.8), MAT("brass_dark"), 0.3), 0.05), xx, y + 190 * s)
    # sparks frozen over the face (lit only)
    lit = lit_of(c); rs = np.random.RandomState(3)
    for i in range(16):
        a = math.radians(rs.uniform(-80, 80)); d = rs.uniform(30, 120) * s
        sx, sy = x - 20 * s + d * math.sin(a), y - 46 * s - d * math.cos(a) * 0.8
        m = emissive("spark", (1.0, 0.55, 0.15), 30 * lit, (0.05, 0.03, 0.02), False)
        o = P.box("spark", L(2.2), L(rs.uniform(8, 18)), 0.2, (0, 0, 5.4), m, 0.05); at(o, sx, sy, 5.4, a)
    # the hammer: its pivot is the end of the haft, lower right
    hx, hy = c["pivot"]; Lh = L(c["haft"])
    haft = P.box("needle_haft", L(16), Lh, L(12), (0, Lh / 2, 0), MAT("walnut"), 0.3)
    head = P.box("needle_head", L(110), L(46), L(26), (-L(10), Lh + L(10), 0), MAT("iron"), 0.6)
    face = P.box("needle_face", L(18), L(52), L(30), (-L(66), Lh + L(10), 0), MAT("steel"), 0.4)
    wedge = P.box("needle_wedge", L(20), L(8), L(14), (0, Lh + L(10), L(6)), MAT("brass_dark"), 0.1)
    o = join([haft, head, face, wedge], "needle_hammer"); at(o, hx, hy, 6.5, ang(c.get("a0", -40)))

# ---------------- Choir: four lancet windows of stained glass ----------------
def stained(w, h, seed, n=512):
    """Leaded glass: small Voronoi panes in deep, slightly muddy jewel tones, each pane mottled, dark lead between."""
    rng = np.random.RandomState(seed); H_ = int(n * h / w); W_ = n; N = 150
    pal = np.array([(0.42, 0.05, 0.04), (0.07, 0.12, 0.40), (0.50, 0.30, 0.07), (0.08, 0.25, 0.10), (0.28, 0.08, 0.30), (0.45, 0.38, 0.22), (0.30, 0.04, 0.03)])
    pts = np.stack([rng.uniform(0, W_, N), rng.uniform(0, H_, N)], -1)
    yy, xx = np.mgrid[0:H_, 0:W_]
    d1 = np.full((H_, W_), 1e9, np.float32); d2 = d1.copy(); cell = np.zeros((H_, W_), np.int32)
    for i, (px, py) in enumerate(pts):        # nearest and second-nearest seed, without a (H, W, N) stack
        di = np.hypot(xx - px, yy - py).astype(np.float32)
        m1 = di < d1; m2 = ~m1 & (di < d2)
        d2 = np.where(m1, d1, np.where(m2, di, d2)); d1 = np.where(m1, di, d1); cell = np.where(m1, i, cell)
    edge = d2 - d1
    col = pal[rng.randint(0, len(pal), N)][cell] * (0.7 + 0.45 * rng.rand(N)[cell])[..., None]
    grey = col.mean(-1, keepdims=True); col = grey + 0.8 * (col - grey)                       # a little muddier
    mott = np.asarray(Image.fromarray((rng.rand(H_ // 8 + 1, W_ // 8 + 1) * 255).astype(np.uint8)).resize((W_, H_), Image.BICUBIC), np.float32) / 255
    col = col * (0.75 + 0.45 * mott)[..., None]
    col = np.clip(col, 0, 1) ** 1.6
    lead = np.clip(1 - edge / 6.0, 0, 1) ** 1.5
    col = col * (1 - lead[..., None]) + 0.006 * lead[..., None]
    return np.dstack([np.clip(col, 0, 1), np.ones((H_, W_))])

def lancets(c):
    lit = lit_of(c); ys, yb, w, r_ = c["ys"], c["ybot"], c["w"], c.get("pointed", 1.45)
    for i, x in enumerate(c["xs"]):
        x0, x1 = x - w / 2, x + w / 2; R = w * r_
        inner = arch_pts(x0, x1, ys, R, yb, 28); outer = arch_pts(x0 - 14, x1 + 14, ys, R + 14, yb + 14, 28)
        P.curve_outline("tracery", [poly_mm(outer), poly_mm(inner)], 3.0, MAT(c.get("framemat", "pewter")), bev=0.4)
        # a mullion and a quatrefoil in the head
        P.box("mullion", L(5), L(yb - ys - 10), 1.2, (*mm(x, (ys + yb) / 2 + 5), 2.0), MAT(c.get("framemat", "pewter")), 0.15)
        apex = min(p[1] for p in inner)
        qf = P.lathe("qf", [(L(8), 2.2), (L(10), 2.4), (L(12), 2.2)], 48, MAT(c.get("framemat", "pewter")), mod=lambda th, r, z: 0.35 * L(10) * np.abs(np.cos(th * 2)))
        at(qf, x, (apex + ys) / 2 + 6)
        xs_, ys_ = zip(*inner); region = (min(xs_), min(ys_), max(xs_), max(ys_))
        img = stained(region[2] - region[0], region[3] - region[1], 30 + i)
        face_mesh(f"glass{i}", inner, region, img, -0.3, emit=0.0)
        m = bpy.data.objects[f"glass{i}"].data.materials[0]; b = m.node_tree.nodes["Principled BSDF"]
        tex = [n for n in m.node_tree.nodes if n.type == "TEX_IMAGE"][0]
        m.node_tree.links.new(tex.outputs[0], b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = 1.1 * lit
        b.inputs["Roughness"].default_value = 0.2; b.inputs["Coat Weight"].default_value = 0.8

# ---------------- Echoes: arches receding into the crypt ----------------
def crypt(c):
    x, yb, w0, ys0 = c["x"], c["ybot"], c["w"], c["ys"]; n = c.get("n", 5)
    for k in range(n):
        t = k / n; w = w0 * (1 - 0.62 * t); ys = ys0 + (yb - ys0) * 0.42 * t; z = 4.2 - 3.6 * t
        R = w * c.get("pointed", 1.35); x0, x1 = x - w / 2, x + w / 2; yk = yb - 20 * t
        outer = arch_pts(x0 - 16, x1 + 16, ys, R + 16, yk + 10, 30); inner = arch_pts(x0, x1, ys, R, yk, 30)
        P.curve_outline(f"arch{k}", [poly_mm(outer), poly_mm(inner)], max(z, 0.5), MAT(c.get("mat", "pewter") if k % 2 == 0 else "iron"), bev=0.35, z=-0.0)
        # voussoir joints
        for a in np.linspace(0.1, 0.9, 7):
            j = int(a * (len(inner) - 2)) + 1; px_, py_ = inner[j]; qx, qy = outer[j]
            P.box("joint", L(2), L(math.hypot(qx - px_, qy - py_)), 0.2, (0, 0, 0), MAT("black"), 0.02)
            o = bpy.context.object; at(o, (px_ + qx) / 2, (py_ + qy) / 2, max(z, 0.5) + 0.02, ang(math.degrees(math.atan2(qx - px_, -(qy - py_)))))
    # the floor of the crypt fades into dark
    bpy.ops.mesh.primitive_plane_add(size=1, location=(*mm(x, (ys0 + yb) / 2 + 60), -0.9)); pl = bpy.context.object
    pl.scale = (L(w0 * 0.42), L(yb - ys0), 1); pl.data.materials.append(MAT("black"))

# ---------------- Gilding: raised cartouches of gold leaf ----------------
def cartouche(c):
    """A frame of raised gold leaf, round-ended, beaded on its outer edge; the switch and its legend sit in the opening."""
    x, y, w, h = c["x"], c["y"], c["w"], c["h"]
    def stadium(w_, h_, n=30):
        r_ = h_ / 2
        return [(x - w_ / 2 + r_ - r_ * math.sin(math.radians(a)), y - r_ * math.cos(math.radians(a))) for a in np.linspace(0, 180, n)] + \
               [(x + w_ / 2 - r_ + r_ * math.sin(math.radians(a)), y + r_ * math.cos(math.radians(a))) for a in np.linspace(0, 180, n)]
    outer = stadium(w, h); hole = stadium(w - 60, h - 60)
    P.curve_outline("leaf", [poly_mm(outer), poly_mm(hole[::-1])], 1.4, MAT("gold_leaf"), bev=0.35)
    mid = stadium(w - 30, h - 30)
    P.curve_outline("leafrib", [poly_mm(stadium(w - 26, h - 26)), poly_mm(stadium(w - 34, h - 34)[::-1])], 0.4, MAT("brass_dark"), bev=0.12, z=1.4)
    for px_, py_ in stadium(w - 10, h - 10, 24)[::1]:
        at(P.lathe("bead", [(0, 1.95), (L(4), 1.8), (L(5), 1.4)], 16, MAT("brass_bright")), px_, py_)

def waxdrop(c):
    """A brass spout under the meter, a drop of red wax hanging from it. The drop swells with the gain reduction."""
    x, y, r = c["x"], c["y"], c["r"]
    sp = P.lathe("spout", [(0, 2.6), (L(10), 2.5), (L(14), 1.8), (L(12), 0.6), (L(16), 0)], 64, MAT("brass")); P.bevel(sp, 0.04); at(sp, x, y - 8)
    R = L(r); prof = [(0, 0.0), (0.30 * R, 0.05 * R), (0.36 * R, 0.4 * R), (0.62 * R, 1.0 * R), (0.78 * R, 1.55 * R), (0.70 * R, 2.0 * R), (0.42 * R, 2.3 * R), (0, 2.38 * R)]
    d = P.lathe("needle_drop", prof, 96, MAT("wax_red"))
    d.rotation_euler[0] = math.pi / 2; bpy.context.view_layer.objects.active = d; d.select_set(True)
    bpy.ops.object.transform_apply(rotation=True); d.select_set(False)
    at(d, x, y, 1.6); d.scale = (c.get("s", 0.8),) * 3

# ---------------- Shear: two crossed blades and a cracked jewel ----------------
def blades(c):
    x, y, Lb = c["x"], c["y"], c["len"]
    for s_ in (1, -1):
        a = math.radians(c.get("angle", 32)) * s_
        blade = [(-14, 30), (14, 30), (10, -Lb * 0.7), (0, -Lb), (-12, -Lb * 0.65)]
        bow = [(r_ * math.sin(t), 70 + r_ * math.cos(t)) for t in np.linspace(0, 2 * math.pi, 40, endpoint=False) for r_ in [38]]
        bowi = [(26 * math.sin(t), 70 + 26 * math.cos(t)) for t in np.linspace(2 * math.pi, 0, 40, endpoint=False)]
        def tr(p): return (x + p[0] * math.cos(a) - p[1] * math.sin(a), y + p[0] * math.sin(a) + p[1] * math.cos(a))
        z0 = 0.0 if s_ > 0 else 1.6
        P.curve_outline("blade", [poly_mm([tr(p) for p in blade])], 1.4, MAT("steel"), bev=0.3, z=z0)
        P.curve_outline("bow", [poly_mm([tr(p) for p in bow]), poly_mm([tr(p) for p in bowi])], 1.8, MAT("blackiron"), bev=0.45, z=z0)
        g = [tr((0, 34)), tr((3, -Lb * 0.6))]
        P.box("fuller", L(3), L(math.hypot(g[1][0] - g[0][0], g[1][1] - g[0][1])), 0.1, (0, 0, 0), MAT("black"), 0.02)
        o = bpy.context.object; at(o, (g[0][0] + g[1][0]) / 2, (g[0][1] + g[1][1]) / 2, z0 + 1.42, ang(math.degrees(math.atan2(g[1][0] - g[0][0], -(g[1][1] - g[0][1])))))

# ---------------- Absolve: the confession board ----------------
def board(c):
    x0, y0, x1, y1 = c["box"]; b = 22
    o_ = poly_mm([(x0 - b, y0 - b), (x1 + b, y0 - b), (x1 + b, y1 + b), (x0 - b, y1 + b)]); i_ = poly_mm([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    P.curve_outline("boardframe", [o_, i_], 2.8, MAT("brass"), bev=0.45)
    (a0, b0), (a1, b1) = mm(x0, y1), mm(x1, y0)
    bpy.ops.mesh.primitive_plane_add(size=1, location=((a0 + a1) / 2, (b0 + b1) / 2, -0.6)); pl = bpy.context.object
    pl.scale = (a1 - a0, b1 - b0, 1); pl.data.materials.append(MAT("black"))
    for xx in np.linspace(x0, x1, c.get("cols", 16) + 1)[1:-1:4]:
        P.box("rule", L(2.2), L(y1 - y0 - 8), 0.5, (*mm(xx, (y0 + y1) / 2), -0.3), MAT("brass_dark"), 0.05)
    for xx, yy in ((x0 - b / 2, y0 - b / 2), (x1 + b / 2, y0 - b / 2), (x0 - b / 2, y1 + b / 2), (x1 + b / 2, y1 + b / 2)):
        at(P.lathe("rv", [(0, 3.4), (L(5), 3.3), (L(8), 2.8)], 24, MAT("brass_dark")), xx, yy)

# ---------------- Pilgrim: the road and its lantern ----------------
def road(c):
    x, yv, yb, wb = c["x"], c["yv"], c["ybot"], c["wb"]
    def edge(t, s_): return (x + s_ * (wb / 2) * (1 - t) ** 1.0 * (1 - 0.94 * t) / (1 - 0.94 * t + 1e-9) * (1 - t * 0.96), yb - (yb - yv) * (1 - (1 - t) ** 1.6))
    T = np.linspace(0, 0.97, 40)
    left = [edge(t, -1) for t in T]; right = [edge(t, 1) for t in T]
    # the road raised a little out of the plate, cobbled by a cell pattern
    xs = [p[0] for p in left + right]; ys = [p[1] for p in left + right]
    X0, X1, Y0, Y1 = min(xs) - 2, max(xs) + 2, min(ys) - 2, max(ys) + 2
    n = 360; ny = int(n * (Y1 - Y0) / (X1 - X0))
    yy, xx = np.mgrid[0:ny, 0:n].astype(np.float32); ax = X0 + xx / (n - 1) * (X1 - X0); ay = Y0 + yy / (ny - 1) * (Y1 - Y0)
    t = 1 - (1 - np.clip((yb - ay) / (yb - yv), 0, 1)) ** (1 / 1.6)
    half = (wb / 2) * (1 - t * 0.96)
    inside = np.abs(ax - x) < half
    persp = 1 / (0.15 + (1 - t))
    u = (ax - x) / np.maximum(half, 1) * 3; v = persp * 4
    cell = np.abs(np.sin(u * np.pi + np.floor(v) * 1.3)) * np.abs(np.sin(v * np.pi))
    Z = 0.9 - 0.35 * (1 - np.clip(cell * 3, 0, 1)) * (1 - t) - 0.5 * t
    (gx0, gy0), (gx1, gy1) = mm(X0, Y1), mm(X1, Y0)
    grid("road", gx0, gx1, gy0, gy1, Z, inside, MAT("stone"))
    # cypresses down both verges, smaller toward the vanishing point
    for k, tt in enumerate((0.08, 0.3, 0.5, 0.66, 0.78)):
        for s_ in (-1, 1):
            ex, ey = edge(tt, s_); sz = 1 - 0.85 * tt
            hx = ex + s_ * (26 * sz + 6); hgt = 120 * sz; wid = 22 * sz + 3
            pts = [(hx - wid / 2, ey), (hx + wid / 2, ey)] + [(hx + wid / 2 * math.sin(math.pi * (1 - q)) * (1 - q * 0.5), ey - hgt * q) for q in np.linspace(0.2, 1, 10)] + \
                  [(hx - wid / 2 * math.sin(math.pi * q) * (0.5 + 0.5 * q), ey - hgt * (1 - q)) for q in np.linspace(0, 0.8, 9)]
            P.curve_outline("cypress", [poly_mm(pts)], 1.6 * sz + 0.4, MAT("blackiron"), bev=0.15 * sz + 0.05)
    # a star at the end of the road
    sx, sy = x, yv - 30
    st = [(sx + (24 if k % 2 == 0 else 8) * math.sin(math.radians(45 * k)), sy - (24 if k % 2 == 0 else 8) * math.cos(math.radians(45 * k))) for k in range(8)]
    P.curve_outline("star", [poly_mm(st)], 1.2, MAT("brass_bright"), bev=0.2)
    # the pilgrim's lantern: always lit, it walks the road with Distance
    lx, ly = c["lantern"]
    body = P.curve_outline("needle_lbody", [[(-L(14), 0), (L(14), 0), (L(10), L(34)), (-L(10), L(34))]], 1.6, MAT("blackiron"), bev=0.2, z=1.2)
    glow_ = P.box("needle_lglass", L(16), L(22), 0.6, (0, L(17), 2.9), emissive("plantern", (1.0, 0.55, 0.18), 6.0, (0.2, 0.1, 0.04), False), 0.08)
    cap_ = P.curve_outline("needle_lcap", [[(-L(16), L(34)), (L(16), L(34)), (0, L(50))]], 1.8, MAT("blackiron"), bev=0.2, z=1.2)
    hnd = P.lathe("needle_lring", [(L(5), 0), (L(7), 0.8), (L(9), 0)], 24, MAT("iron"), loc=(0, L(56), 1.8))
    o = join([body, glow_, cap_, hnd], "needle_lantern"); at(o, lx, ly, 1.2)

def nothing(c): pass

def register():
    SC.BUILD.update(meter=meter, shroud=shroud, grille=grille, rod=rod, lantern=lantern, anvil=anvil, lancets=lancets, crypt=crypt,
                    cartouche=cartouche, waxdrop=waxdrop, blades=blades, board=board, road=road, glow=nothing)
    T = SC.MAT.__defaults__
    _orig = SC.MAT
    extra = {"velvet_plum": ("velvet", (0.045, 0.012, 0.035), {}), "gold_leaf": ("brass", (0.82, 0.62, 0.26), {}),
             "stone": ("bone", (0.075, 0.068, 0.058), {})}
    def MAT2(name):
        if name in extra:
            fam, col, kw = extra[name]; return P.mat(name, fam, col, seed=abs(hash(name)) % 1000, **dict(kw))
        return _orig(name)
    SC.MAT = MAT2
    globals()["MAT"] = MAT2
