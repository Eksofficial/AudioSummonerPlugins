"""Sanctum's offline faceplate renderer: the shared kit (numpy + Pillow only).

Every surface is a height map (in pixels at the render scale) and an albedo, lit by one light from the top-left:
Lambert diffuse, a Blinn highlight, ambient occlusion from the height map, and cast shadows found by marching
towards the light. The plugin only places these images, turns knobs through filmstrips, and adds glow.

Started from the faceplate renderer Kristoff sent (one top-left light, height-map shading, layered export), rewritten
without scipy.
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import os

FONTS = os.path.join(os.path.dirname(__file__), "..", "..", "..", "..", "Common", "Fonts")
LIGHT = np.array([-0.55, -0.65, 0.52]); LIGHT /= np.linalg.norm(LIGHT)
HALF = LIGHT + np.array([0.0, 0.0, 1.0]); HALF /= np.linalg.norm(HALF)
L2 = LIGHT[:2] / np.linalg.norm(LIGHT[:2])
WARM = np.array([1.08, 0.94, 0.74])                  # the room's light is warm, like a lamp
TAN = LIGHT[2] / np.linalg.norm(LIGHT[:2])           # rise per pixel towards the light

def font(name, size): return ImageFont.truetype(os.path.join(FONTS, name), int(size))

class Rng:
    def __init__(self, seed): self.r = np.random.RandomState(seed)

def blur(a, sx, sy=None):
    sy = sx if sy is None else sy
    if sx <= 0 and sy <= 0: return a
    p = int(3 * max(sx, sy)) + 2
    pad = ((p, p), (p, p)) + ((0, 0),) * (a.ndim - 2)
    b = np.pad(a, pad, mode="reflect")
    H, W = b.shape[:2]
    fy = np.fft.fftfreq(H)[:, None]; fx = np.fft.rfftfreq(W)[None, :]
    g = np.exp(-2.0 * np.pi ** 2 * ((sx * fx) ** 2 + (sy * fy) ** 2))
    if b.ndim == 2: r = np.fft.irfft2(np.fft.rfft2(b) * g, s=(H, W))
    else: r = np.dstack([np.fft.irfft2(np.fft.rfft2(b[..., c]) * g, s=(H, W)) for c in range(b.shape[2])])
    return r[p:-p, p:-p]

def fbm(rng, shape, scales=(3, 9, 27, 81), weights=(0.15, 0.25, 0.35, 0.25)):
    out = np.zeros(shape)
    for s, w in zip(scales, weights):
        n = blur(rng.r.randn(*shape), s)
        out += w * n / (n.std() + 1e-9)
    return out / (np.abs(out).max() + 1e-9)

def canvas(w, h): return Image.new("L", (int(w), int(h)), 0)
def arr(img): return np.asarray(img, float) / 255.0

def disc(w, h, cx, cy, r):
    y, x = np.mgrid[0:h, 0:w]
    return np.clip(r - np.hypot(x - cx, y - cy) + 0.5, 0, 1)

def ring(w, h, cx, cy, r0, r1):
    y, x = np.mgrid[0:h, 0:w]; d = np.hypot(x - cx, y - cy)
    return np.clip(np.minimum(d - r0 + 0.5, r1 - d + 0.5), 0, 1)

def text(w, h, s, cx, cy, size, face, spacing=0.0, angle=0.0):
    f = font(face, size)
    m = canvas(w, h); d = ImageDraw.Draw(m)
    ws = [d.textlength(c, font=f) for c in s]
    total = sum(ws) + spacing * (len(s) - 1)
    x = cx - total / 2
    for c, cw in zip(s, ws):
        d.text((x, cy), c, font=f, fill=255, anchor="lm"); x += cw + spacing
    return arr(m)

def arc_text(w, h, s, cx, cy, r, mid_deg, size, face, spacing=1.0):
    """Letters along a circle, upright to its centre (0 deg = up, clockwise)."""
    f = font(face, size)
    out = np.zeros((h, w))
    d0 = ImageDraw.Draw(canvas(4, 4))
    ws = [d0.textlength(c, font=f) + spacing for c in s]
    tot = sum(ws)
    a = np.deg2rad(mid_deg) - tot / 2 / r
    for c, cw in zip(s, ws):
        am = a + cw / 2 / r
        g = canvas(size * 2, size * 2); ImageDraw.Draw(g).text((size, size), c, font=f, fill=255, anchor="mm")
        g = g.rotate(-np.rad2deg(am), resample=Image.BICUBIC)
        gx, gy = cx + r * np.sin(am), cy - r * np.cos(am)
        x0, y0 = int(round(gx - size)), int(round(gy - size))
        ga = arr(g)
        xs0, ys0 = max(0, x0), max(0, y0); xs1, ys1 = min(w, x0 + 2 * size), min(h, y0 + 2 * size)
        if xs1 > xs0 and ys1 > ys0:
            out[ys0:ys1, xs0:xs1] = np.maximum(out[ys0:ys1, xs0:xs1], ga[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0])
        a += cw / r
    return out

def lines(w, h, segs, width):
    m = canvas(w, h); d = ImageDraw.Draw(m)
    for s in segs: d.line(s, fill=255, width=int(width))
    return arr(m)

def normals(h):
    gy, gx = np.gradient(h)
    nz = 1.0 / np.sqrt(1 + gx * gx + gy * gy)
    return -gx * nz, -gy * nz, nz

def cast_shadow(h, reach=120, step=1.5):
    """1 where the surface is in shadow: something towards the light stands higher than the ray to it."""
    H, W = h.shape
    p = int(reach) + 4
    b = np.pad(h, p, mode="edge")
    sh = np.zeros_like(h)
    t = step
    while t < reach:
        dx, dy = L2[0] * t, L2[1] * t
        ix, iy = int(np.floor(dx)), int(np.floor(dy)); fx, fy = dx - ix, dy - iy
        def at(ox, oy): return b[p + oy:p + oy + H, p + ox:p + ox + W]
        s = (at(ix, iy) * (1 - fx) * (1 - fy) + at(ix + 1, iy) * fx * (1 - fy)
             + at(ix, iy + 1) * (1 - fx) * fy + at(ix + 1, iy + 1) * fx * fy)
        sh = np.maximum(sh, np.clip((s - (h + t * TAN)) / 2.0, 0, 1))
        t += step if t < 30 else step * 2
    return sh

def ao(h, r1=6, r2=24, k1=10.0, k2=30.0):
    a = np.exp(-np.clip(blur(h, r1) - h, 0, None) / k1)
    a *= np.exp(-np.clip(blur(h, r2) - h, 0, None) / k2)
    return np.clip(a, 0.2, 1.0)

def light(h, albedo, spec, shin, ambient=0.15, diffuse=0.95, shadow=None, occl=None, tint=(1.0, 0.93, 0.8), soft=2.0):
    """The one light. albedo HxWx3; spec and shin per pixel (arrays or numbers)."""
    nx, ny, nz = normals(h)
    nl = np.clip(nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2], 0, 1)
    nh = np.clip(nx * HALF[0] + ny * HALF[1] + nz * HALF[2], 0, 1)
    sh = cast_shadow(h) if shadow is None else shadow
    sh = blur(sh, soft)
    oc = ao(h) if occl is None else occl
    direct = nl * (1 - 0.85 * sh)
    col = albedo * (ambient * oc + diffuse * direct * (0.55 + 0.45 * oc))[..., None] * WARM[None, None]
    hl = spec * nh ** shin * (1 - sh) * oc
    col = col + hl[..., None] * np.array(tint)[None, None]
    return np.clip(col, 0, 1)

def to_srgb(c): return np.clip(c, 0, 1) ** (1 / 2.2)
def from_srgb(c): return np.clip(c, 0, 1) ** 2.2

def down(rgba, f=2):
    """Area average by f, on premultiplied colour."""
    H, W = rgba.shape[:2]; H2, W2 = H // f, W // f
    a = rgba[:H2 * f, :W2 * f]
    if a.shape[2] == 4:
        pm = a.copy(); pm[..., :3] *= pm[..., 3:4]
        pm = pm.reshape(H2, f, W2, f, 4).mean(axis=(1, 3))
        al = pm[..., 3:4]
        pm[..., :3] = np.where(al > 1e-6, pm[..., :3] / np.maximum(al, 1e-6), 0)
        return pm
    return a.reshape(H2, f, W2, f, a.shape[2]).mean(axis=(1, 3))

def save(path, rgba_lin, f=2):
    """Linear light in, sRGB PNG out, downsampled by f."""
    a = down(rgba_lin, f) if f > 1 else rgba_lin
    out = a.copy(); out[..., :3] = to_srgb(out[..., :3])
    mode = "RGBA" if out.shape[2] == 4 else "RGB"
    Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), mode).save(path, optimize=True)

def rune_glyphs(rng, n, gw, gh):
    """Rune-like glyphs: a stave and two or three branches, as line segments in a gw x gh box."""
    out = []
    for _ in range(n):
        segs = [((0.5, 0.0), (0.5, 1.0))]
        for _ in range(rng.r.randint(1, 4)):
            k = rng.r.randint(6)
            y0 = rng.r.choice([0.0, 0.25, 0.5])
            if k == 0: segs.append(((0.5, y0), (1.0, y0 + 0.3)))
            elif k == 1: segs.append(((0.5, y0), (0.0, y0 + 0.3)))
            elif k == 2: segs.append(((0.0, y0), (1.0, y0 + 0.5)))
            elif k == 3: segs.append(((0.5, y0 + 0.25), (1.0, y0)))
            elif k == 4: segs.append(((0.5, y0 + 0.25), (0.0, y0)))
            else: segs.append(((0.15, y0 + 0.25), (0.85, y0 + 0.25)))
        out.append([((a[0] * gw, a[1] * gh), (b[0] * gw, b[1] * gh)) for a, b in segs])
    return out

def pool(W, H, cx=0.42, cy=0.34, rx=0.95, ry=0.70, floor=0.38, edge=26):
    """The room's light: a dim pool from the top-left over the plate, falling off to the edges and the foot (a multiplier,
    baked into the plate so the mood is in the pixels)."""
    yy, xx = np.mgrid[0:H, 0:W] + 0.5
    d = np.hypot((xx / W - cx) / rx, (yy / H - cy) / ry)
    v = floor + (1 - floor) * np.clip(1 - d, 0, 1) ** 1.3
    e = np.clip(np.minimum(np.minimum(xx, W - xx), np.minimum(yy, H - yy)) / (edge * 4), 0, 1)
    return v * (0.55 + 0.45 * e)
