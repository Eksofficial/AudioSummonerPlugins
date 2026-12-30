"""Puts Flagellant's layers together the way the plugin will (at 2x), to look at before any code. python3 -I preview.py DIR OUT.png"""
import sys, json
import numpy as np
from PIL import Image
D, OUT = sys.argv[1], sys.argv[2]
lay = json.load(open(f"{D}/layout.json")); L = lay["layout"]; k = lay["scale"] / 2.0   # render px -> 2x px
def load(n): return np.asarray(Image.open(f"{D}/{n}.png").convert("RGBA"), float) / 255.0
def over(dst, src, x, y, add=False, alpha=1.0):
    h, w = src.shape[:2]; x, y = int(round(x)), int(round(y))
    x0, y0, x1, y1 = max(0, x), max(0, y), min(dst.shape[1], x + w), min(dst.shape[0], y + h)
    s = src[y0 - y:y1 - y, x0 - x:x1 - x]; d = dst[y0:y1, x0:x1]
    a = s[..., 3:4] * alpha
    d[..., :3] = d[..., :3] + s[..., :3] * a if add else d[..., :3] * (1 - a) + s[..., :3] * a
    d[..., 3:4] = np.maximum(d[..., 3:4], a)
def frame(strip, n, i): return strip[i * n:(i + 1) * n]
def rotate(img, deg, pivot):
    im = Image.fromarray((img * 255).astype(np.uint8), "RGBA")
    return np.asarray(im.rotate(-deg, resample=Image.BICUBIC, center=pivot), float) / 255.0

bg = np.zeros((1000 + 40, 292 + 40, 4)); bg[..., :3] = 0.03; bg[..., 3] = 1
dst = bg; ox = oy = 20
plate = load("plate"); over(dst, plate, ox, oy)
values = dict(vow=0.55, penance=0.35, omen=0.25, absolution=0.5, tithe=0.0, communion=1.0, veil=0.2)
for kb in L["knobs"]:
    R = kb["R"]; name = "knob_" + kb["id"]
    if name not in lay["strips"]: name = "knob_l" if R > 55 else ("knob_m" if R > 40 else "knob_s")
    n = lay["strips"][name] // 2
    st = load(name); fr = frame(st, n, int(round(values[kb["id"]] * 63)))
    over(dst, fr, ox + kb["x"] * 0.5 - n / 2, oy + kb["y"] * 0.5 - n / 2)
# meter: needle shadow, needle, pivot, glass
me = L["meter"]; nd = load("needle"); sh = load("needle_shadow"); pv = lay["needle_pivot"] / 2
deg = -58 + 116 * 0.42
cx, cy = ox + me["x"] / 2, oy + me["y"] / 2
for img, dx, dy in ((sh, 3, 3.5), (nd, 0, 0)):
    h, w = img.shape[:2]
    pad = np.zeros((2 * h, 2 * h, 4)); pad[h - int(pv):h - int(pv) + h, h - w // 2:h - w // 2 + w] = img
    rot = rotate(pad, deg, (h, h))
    over(dst, rot, cx - h + dx, cy - h + dy)
cap = load("pivot"); over(dst, cap, cx - cap.shape[1] / 2, cy - cap.shape[0] / 2)
gl = load("glass"); over(dst, gl, cx - gl.shape[1] / 2, cy - gl.shape[0] / 2, add=True)
lv = load("lever"); n = lay["lever"] // 2
over(dst, frame(lv, n, 0), ox + L["voice"]["x"] / 2 - n / 2, oy + L["voice"]["y"] / 2 - n / 2)
tg = load("toggle"); n = lay["toggle"] // 2
over(dst, frame(tg, n, 1), ox + L["toggle"]["x"] / 2 - n / 2, oy + L["toggle"]["y"] / 2 - n / 2)
bt = load("button"); n = lay["button"] // 2
over(dst, frame(bt, n, 0), ox + L["button"]["x"] / 2 - n / 2, oy + L["button"]["y"] / 2 - n / 2)
fl = load("flame"); c = L["candle"]
gy, gx = np.mgrid[0:120, 0:120]
glow = np.dstack([np.ones((120, 120)), np.full((120, 120), 0.45), np.full((120, 120), 0.12), 0.35 * np.exp(-(np.hypot(gx - 60, gy - 60) / 26) ** 2)])
over(dst, glow, ox + c["x"] / 2 - 60, oy + c["y"] / 2 - 75, add=True)
over(dst, fl, ox + c["x"] / 2 - fl.shape[1] / 2, oy + c["y"] / 2 - fl.shape[0] + 12)
lp = load("lamp")
for i, g in enumerate(L["guilt"]):
    if i < 2: over(dst, lp, ox + g["x"] / 2 - lp.shape[1] / 2, oy + g["y"] / 2 - lp.shape[0] / 2)
im = Image.fromarray((np.clip(dst, 0, 1) * 255).astype(np.uint8), "RGBA").convert("RGB")
im.save(OUT)
if len(sys.argv) > 3:   # also the bay alone at 1x (composite@1x)
    im.crop((ox, oy, ox + 292, oy + 1000)).resize((146, 500), Image.LANCZOS).save(sys.argv[3])
print("ok")
