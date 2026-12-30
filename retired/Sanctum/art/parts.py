"""Sanctum's shared parts: knob families as filmstrips, toggles, buttons, lamps and needles, all under the one light."""
import numpy as np
from PIL import Image, ImageDraw
import sart as S

FRAMES = 64
SIZES = dict(s=30, m=44, l=60)   # cap radius at the 4x render scale

# knob families: cap colour, gloss, the skirt round it, the shape, the line that shows where it points
FAM = {
    "bone":     dict(cap=(0.66, 0.56, 0.40), spec=0.28, shin=14, skirt="knurl", skirtc=(0.50, 0.33, 0.11), shape="dome", mark="rune", ink=(0.035, 0.022, 0.015)),
    "bakelite": dict(cap=(0.018, 0.016, 0.015), spec=0.55, shin=40, skirt="ribs", skirtc=(0.02, 0.018, 0.016), shape="dome", mark="line", ink=(0.80, 0.78, 0.72)),
    "chicken":  dict(cap=(0.020, 0.018, 0.016), spec=0.6, shin=45, skirt="none", skirtc=(0.02, 0.018, 0.016), shape="chicken", mark="pointer", ink=(0.80, 0.78, 0.72)),
    "alu":      dict(cap=(0.48, 0.48, 0.47), spec=0.9, shin=30, skirt="knurl", skirtc=(0.40, 0.40, 0.40), shape="flat", mark="groove", ink=(0.02, 0.02, 0.02), brushed=True),
    "ivory":    dict(cap=(0.72, 0.64, 0.48), spec=0.45, shin=28, skirt="ribs", skirtc=(0.62, 0.54, 0.40), shape="dome", mark="line", ink=(0.03, 0.02, 0.015)),
    "oxblood":  dict(cap=(0.16, 0.012, 0.010), spec=0.6, shin=40, skirt="ribs", skirtc=(0.12, 0.01, 0.008), shape="dome", mark="line", ink=(0.80, 0.70, 0.45)),
    "copper":   dict(cap=(0.55, 0.22, 0.10), spec=0.9, shin=30, skirt="knurl", skirtc=(0.45, 0.18, 0.08), shape="flat", mark="groove", ink=(0.03, 0.015, 0.01), brushed=True),
    "jade":     dict(cap=(0.10, 0.20, 0.14), spec=0.65, shin=50, skirt="knurl", skirtc=(0.50, 0.33, 0.11), shape="dome", mark="line", ink=(0.75, 0.62, 0.30)),
    "skull":    dict(cap=(0.62, 0.58, 0.50), spec=0.25, shin=12, skirt="none", skirtc=(0.6, 0.55, 0.45), shape="chicken", mark="pointer", ink=(0.06, 0.03, 0.02)),
}

def _sample(a, u, v, n):
    u = np.clip(u + n, 0, 2 * n - 2); v = np.clip(v + n, 0, 2 * n - 2)
    i, j = np.floor(v).astype(int), np.floor(u).astype(int); fu, fv = u - j, v - i
    return a[i, j] * (1 - fu) * (1 - fv) + a[i, j + 1] * fu * (1 - fv) + a[i + 1, j] * (1 - fu) * fv + a[i + 1, j + 1] * fu * fv

def knob_strip(rng, fam, R, seal=False, frames=FRAMES):
    F = FAM[fam]
    n = int(2 * R + 12) + (int(2 * R + 12) % 2)
    if F["shape"] == "chicken": n = int(2.3 * R + 12) + (int(2.3 * R + 12) % 2)
    c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    X, Y = xx - c, yy - c
    r = np.hypot(X, Y)
    tex = S.fbm(rng, (n * 2, n * 2), (1.5, 4, 12, 30)); grain = S.blur(rng.r.randn(n * 2, n * 2), 0.8)
    brushed = S.blur(rng.r.randn(n * 2, n * 2), 6, 0.4) if F.get("brushed") else None
    sealr = rng.r.uniform(0.85, 1.15, 9)
    cap, skc, ink = np.array(F["cap"]), np.array(F["skirtc"]), np.array(F["ink"])
    out = []
    for k in range(frames):
        rot = np.deg2rad(-135 + 270 * k / (frames - 1))
        u = X * np.cos(rot) + Y * np.sin(rot); v = -X * np.sin(rot) + Y * np.cos(rot)
        th = np.arctan2(u, -v)
        bt = _sample(tex, u, v, n); bg = _sample(grain, u, v, n)
        def seg(ax, ay, bx, by, w):
            px, py = u - ax, v - ay; dx, dy = bx - ax, by - ay
            t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1)
            return np.clip(w - np.hypot(px - t * dx, py - t * dy) + 0.5, 0, 1)
        if F["shape"] == "chicken":
            m = Image.new("L", (n * 2, n * 2), 0); d = ImageDraw.Draw(m)
            pts = [(0, -1.12 * R), (0.30 * R, -0.25 * R), (0.42 * R, 0.30 * R), (0.25 * R, 0.62 * R), (-0.25 * R, 0.62 * R), (-0.42 * R, 0.30 * R), (-0.30 * R, -0.25 * R)]
            cr, sr = np.cos(rot), np.sin(rot)
            P = [((c + px * cr - py * sr) * 2, (c + px * sr + py * cr) * 2) for px, py in pts]
            d.polygon(P, fill=255)
            mk = S.arr(m.resize((n, n), Image.LANCZOS))
            body = S.blur(mk, 0.12 * R)
            h = (0.30 * R + 0.30 * R * np.clip(body * 1.8 - 0.35, 0, 1)) * (mk > 0.02) + 0.25 * bg * (mk > 0.02)
            disc = r < 0.42 * R
            h = np.where(disc, np.maximum(h, 0.62 * R + 0.06 * R * np.sqrt(np.clip(1 - (r / (0.42 * R)) ** 2, 0, 1))), h)
            ind = seg(0, -0.45 * R, 0, -1.0 * R, max(1.4, 0.04 * R)) * (mk > 0.5)
            alb = cap[None, None] * np.clip(0.9 + 0.2 * bt, 0.7, 1.2)[..., None] * np.ones((n, n, 1))
            alb = alb * (1 - ind[..., None]) + ink[None, None] * ind[..., None]
            spec = np.full((n, n), F["spec"]); shin = np.full((n, n), float(F["shin"]))
            h = S.blur(h, 0.6)
            a = np.clip(mk * 1.15, 0, 1)
            col = S.light(h, alb, spec, shin, shadow=S.cast_shadow(h, reach=0.8 * R) * (mk > 0.02))
            # its own shadow on the plate (a chicken head is not round, so it travels with the knob)
            shp = S.cast_shadow(h, reach=1.2 * R)
            sa = 0.65 * S.blur(shp, 3.0) * (1 - a)
            al = a + sa
            rgb = np.where(al[..., None] > 0, col * a[..., None] / np.maximum(al, 1e-6)[..., None], 0)
            out.append(np.dstack([rgb, al]))
            continue
        rb = 0.80 * R if F["skirt"] != "none" else R
        ts = np.clip((R - r) / (0.07 * R), 0, 1)
        if F["skirt"] == "knurl":
            hs = (0.30 * R) * (0.55 + 0.45 * ts) + 0.035 * R * np.cos(th * (36 if R > 50 else 24)) * (r > 0.86 * R)
        else:
            hs = (0.34 * R) * (0.5 + 0.5 * ts) + 0.05 * R * np.clip(np.cos(th * (18 if R > 40 else 12)), -0.3, 1) * (r > 0.84 * R)
        q = np.clip(r / rb, 0, 1)
        if F["shape"] == "flat":
            hb = 0.44 * R + 0.03 * R * np.clip(1 - q, 0, 1) - 0.10 * R * np.clip((q - 0.9) / 0.1, 0, 1) ** 2
        else:
            hb = 0.34 * R + 0.24 * R * np.sqrt(np.clip(1 - q ** 2.4, 0, 1))
        h = np.where(r <= rb, hb, np.where(r <= R, hs, 0.0))
        lw = max(1.5, 0.045 * R)
        mark = F["mark"]
        if mark == "rune":
            ind = np.maximum.reduce([seg(0, -0.08 * R, 0, -0.66 * R, lw), seg(0, -0.66 * R, -0.2 * R, -0.46 * R, lw), seg(0, -0.66 * R, 0.2 * R, -0.46 * R, lw)])
            depth = 0.05 * R
        elif mark == "groove":
            ind = seg(0, -0.15 * R, 0, -0.95 * R, lw); depth = 0.05 * R
        else:
            ind = seg(0, -0.2 * R, 0, -0.95 * R, lw * 1.1); depth = 0.012 * R
        ind *= (r < R)
        h = h - depth * S.blur(ind, 0.7)
        if F.get("brushed"):
            bb = _sample(brushed, u, v, n)
            # machined: concentric rings on the face
            h = h + np.where(r <= rb, 0.25 * np.sin(r * 2.2) + 0.2 * bb, 0.2 * bg)
        else:
            h = h + np.where(r <= rb, 0.4 * bg + 0.6 * bt, 0.25 * bg)
        capc = cap[None, None] * np.clip(0.88 + 0.25 * bt, 0.6, 1.2)[..., None]
        if fam == "bone":
            yell = np.clip((q - 0.5) * 1.5, 0, 1)
            capc = capc * (1 - 0.25 * yell)[..., None] + np.array([0.40, 0.28, 0.12])[None, None] * 0.25 * yell[..., None]
        alb = np.where((r <= rb)[..., None], capc, skc[None, None] * np.clip(0.85 + 0.35 * bt, 0.5, 1.3)[..., None])
        alb = alb * (1 - ind[..., None]) + ink[None, None] * ind[..., None]
        spec = np.where(r <= rb, F["spec"], 0.85 if F["skirt"] == "knurl" else F["spec"])
        shin = np.where(r <= rb, float(F["shin"]), 34.0 if F["skirt"] == "knurl" else float(F["shin"]))
        if seal:
            sa_ = np.deg2rad(140); scx, scy = 0.50 * R * np.sin(sa_), -0.50 * R * np.cos(sa_)
            du, dv = u - scx, v - scy
            ph = np.arctan2(du, -dv)
            rr = 0.23 * R * (1 + 0.24 * np.interp(ph, np.linspace(-np.pi, np.pi, 9), sealr - 1))
            dd = np.hypot(du, dv)
            sm = np.clip((rr - dd) / 2.5, 0, 1)
            hw = 0.10 * R * np.sqrt(np.clip(1 - (dd / rr) ** 2, 0, 1)) ** 0.5
            emb = np.clip(1.6 - np.minimum(np.abs(du), np.abs(dv)), 0, 1) * (dd < rr * 0.55)
            hw = hw - 0.025 * R * emb + 0.02 * R * (np.abs(dd - rr * 0.72) < 1.2)
            h = h * (1 - sm) + (np.maximum(h, hb) + hw) * sm
            alb = alb * (1 - sm[..., None]) + np.array([0.30, 0.018, 0.012])[None, None] * np.clip(0.9 + 0.3 * bt, 0.6, 1.2)[..., None] * sm[..., None]
            spec = spec * (1 - sm) + 0.8 * sm; shin = shin * (1 - sm) + 40 * sm
        h = S.blur(h, 0.5)
        a = np.clip(R - r + 0.5, 0, 1)
        col = S.light(h, alb, spec, shin, shadow=S.cast_shadow(h, reach=0.8 * R) * (r <= R))
        out.append(np.dstack([col, a]))
    return np.concatenate(out, axis=0), n

def _with_shadow(h, col, mask, reach, strength=0.7, soft=2.5):
    sh = S.cast_shadow(h, reach=reach)
    a = np.clip(mask, 0, 1)
    sa = strength * S.blur(sh, soft) * (1 - a)
    al = a + sa
    return np.dstack([np.where(al[..., None] > 0, col * a[..., None] / np.maximum(al, 1e-6)[..., None], 0), al])

def toggle_strip(rng, metal):
    """A bat toggle, down (off) then up (on)."""
    n = 120; c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    colr = dict(chrome=(0.55, 0.54, 0.52), brass=(0.55, 0.36, 0.12), black=(0.03, 0.03, 0.03))[metal]
    out = []
    for up in (False, True):
        sgn = -1 if up else 1
        t = np.clip(sgn * (yy - c) / 44, -0.2, 1.0)
        wd = 5 + 3.5 * np.clip(t, 0, 1)
        bat = (t >= -0.1) & (t <= 1.0) & (np.abs(xx - c) < wd)
        ball = np.hypot(xx - c, yy - (c + sgn * 44)) < 9
        m = (bat | ball).astype(float)
        across = np.sqrt(np.clip(1 - ((xx - c) / np.maximum(wd, 1)) ** 2, 0, 1))
        h = np.where(bat, 12 + 20 * np.clip(t, 0, 1) + 3 * across, 0)
        db = np.hypot(xx - c, yy - (c + sgn * 44))
        h = np.where(ball, np.maximum(h, 32 + 8 * np.sqrt(np.clip(1 - (db / 9) ** 2, 0, 1))), h)
        h = S.blur(h, 0.7) * (S.blur(m, 0.7) > 0.05)
        alb = np.ones((n, n, 3)) * np.array(colr)
        col = S.light(h, alb, 0.95, 40, shadow=S.cast_shadow(h, reach=70), tint=(1, 0.97, 0.9))
        out.append(_with_shadow(h, col, S.blur(m, 0.6) * 1.3, 70))
    return np.concatenate(out, axis=0), n

def button_strip(rng, colr, R=20):
    """A round push button, out then pressed."""
    n = int(4 * R); c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    r = np.hypot(xx - c, yy - c)
    out = []
    for top in (0.7 * R, 0.35 * R):
        h = np.where(r < R, top + 0.25 * R * np.sqrt(np.clip(1 - (r / R) ** 2, 0, 1)), 0)
        h = np.where((r < R) & (r > 0.85 * R), h - 1.5, h)
        alb = np.array(colr)[None, None] * np.clip(0.9 + 0.3 * S.fbm(rng, (n, n), (2, 5, 12, 25)), 0.5, 1.3)[..., None]
        col = S.light(S.blur(h, 0.6), alb, 0.8, 30, shadow=S.cast_shadow(h, reach=40))
        out.append(_with_shadow(h, col, np.clip(R - r + 0.5, 0, 1), 40))
    return np.concatenate(out, axis=0), n

LAMP = dict(red=(1.0, 0.10, 0.05), amber=(1.0, 0.55, 0.12), green=(0.35, 1.0, 0.25), blue=(0.30, 0.55, 1.0), white=(1.0, 0.92, 0.75), violet=(0.75, 0.3, 1.0))

def lamp_lit(colr, rad=11):
    n = int(rad * 6); c = n / 2
    yy, xx = np.mgrid[0:n, 0:n] + 0.5
    r = np.hypot(xx - c, yy - c)
    dome = np.clip(rad - r + 0.5, 0, 1)
    hot = np.clip(1 - np.hypot(xx - c + rad * 0.25, yy - c + rad * 0.25) / (rad * 0.8), 0, 1)
    base = np.array(LAMP[colr])
    col = base[None, None] * (0.75 + 0.25 * hot)[..., None] + (1 - base)[None, None] * (0.7 * hot ** 2.5)[..., None]
    glow = 0.5 * np.exp(-(r / (rad * 1.3)) ** 2) * (1 - dome)
    return np.dstack([np.clip(col, 0, 1), np.clip(dome * (0.85 + 0.15 * hot) + glow, 0, 1)])

def needle_set(rng, fr, colr=(0.035, 0.03, 0.04), tip=(0.30, 0.012, 0.01), capc=(0.50, 0.33, 0.11), glass=True):
    """A needle pointing up from its pivot at (w/2, pv), its shadow, a pivot cap and the glass over the face (radius fr)."""
    w, hh = 40, int(fr * 1.05 + 40)
    pv = hh - 30
    yy, xx = np.mgrid[0:hh, 0:w] + 0.5
    length = fr * 0.90
    t = np.clip((pv - yy) / length, -0.25, 1)
    wd = np.where(t >= 0, 2.6 * (1 - t) + 0.7, 3.0)
    m = S.blur(((np.abs(xx - w / 2) < wd) & (t > -0.22) & (t < 1)).astype(float), 0.6)
    h = 6 + 1.5 * np.sqrt(np.clip(1 - ((xx - w / 2) / np.maximum(wd, 0.5)) ** 2, 0, 1))
    alb = np.ones((hh, w, 3)) * np.array(colr)
    alb = np.where((t > 0.55)[..., None], np.array(tip)[None, None], alb)
    col = S.light(h * (m > 0.05), alb, 0.8, 40, shadow=np.zeros_like(h))
    nd = np.dstack([col, np.clip(m * 1.4, 0, 1)])
    shd = np.dstack([np.zeros((hh, w, 3)), 0.55 * S.blur(m, 2.2)])
    n = 60; c = n / 2
    py, px = np.mgrid[0:n, 0:n] + 0.5
    r = np.hypot(px - c, py - c)
    hc = np.where(r < 13, 10 + 6 * np.sqrt(np.clip(1 - (r / 13) ** 2, 0, 1)), 0)
    colc = S.light(S.blur(hc, 0.5), np.array(capc)[None, None] * np.ones((n, n, 1)), 0.9, 30, shadow=S.cast_shadow(hc, reach=30))
    cap = _with_shadow(hc, colc, np.clip(13 - r + 0.5, 0, 1), 30, 0.6, 2)
    gn = int(2 * fr + 8); gc = gn / 2
    gy, gx = np.mgrid[0:gn, 0:gn] + 0.5
    gr = np.hypot(gx - gc, gy - gc)
    inside = np.clip(fr - gr + 0.5, 0, 1)
    refl = np.clip(1 - np.hypot(gx - gc * 0.62, gy - gc * 0.55) / (fr * 0.75), 0, 1) ** 2.2
    crescent = refl * np.clip((np.hypot(gx - gc * 1.15, gy - gc * 1.2) - fr * 0.78) / 10, 0, 1)
    rim = np.clip(1 - np.abs(gr - fr + 3) / 3, 0, 1) * 0.25
    ga = np.clip((0.22 * crescent + rim + 0.03) * inside, 0, 1) if glass else np.zeros_like(inside)
    gl = np.dstack([np.ones((gn, gn, 3)) * np.array([0.95, 0.93, 0.88]), ga])
    return nd, shd, cap, gl, pv
