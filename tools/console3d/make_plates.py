"""Turn console_scene.py's renders into a console's Assets: base and lit JPEGs and the glass sheen PNG for every page and skin.
python3 -I make_plates.py <renders dir> <layouts dir> <Assets dir> [dark back profile .json] [--band 410,135 0,4,5]
--band top,height pages: these pages' pictures keep only that part of the window (Console::bandPage; Chisel's tabs).
renders: <skin>_<base|lit>_p<n>/plate.png + readout.json; layouts: <skin>_p<n>.json (the plugin's SK_LAYOUT dumps).
The dark skin's back plate takes the 2D dark skin's plain grey, row by row, from the profile (keeps the render's light and shade)."""
import sys, os, json, re
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
BAND, BANDED = None, ()
if "--band" in sys.argv:
    i = sys.argv.index("--band"); BAND = tuple(int(v) for v in sys.argv[i + 1].split(",")); BANDED = tuple(int(v) for v in sys.argv[i + 2].split(",")); del sys.argv[i:i + 3]
src, laydir, dst = sys.argv[1], sys.argv[2], sys.argv[3]
BACK = json.load(open(sys.argv[4])) if len(sys.argv) > 4 else None
W, H = 900, 624

def back_mask(size, lay):
    """1 where the back plate shows, 0 on the panels (soft by a pixel at the edge)."""
    k = size[0] / W
    m = Image.new("L", size, 255); d = ImageDraw.Draw(m)
    for e in lay["panels"]:
        if e["well"]: continue
        x, y, w, h = e["r"]
        d.rounded_rectangle([x * k, y * k, (x + w) * k - 1, (y + h) * k - 1], radius=10 * k, fill=0)
    for e in lay["keys"]:                                    # keys that sit in a well keep their own faces (Chisel's strip of tabs)
        x, y, w, h = e["r"]
        d.rounded_rectangle([(x - 2) * k, (y - 2) * k, (x + w + 2) * k - 1, (y + h + 2) * k - 1], radius=6 * k, fill=0)
    return np.asarray(m.filter(ImageFilter.GaussianBlur(k * 0.6))).astype(np.float32)[..., None] / 255.0

def retint_back(img, lay):
    a = np.asarray(img).astype(np.float32); k = img.width / W
    m = back_mask(img.size, lay)
    cols = np.r_[int(18 * k):int(882 * k)]
    ref = np.zeros((img.height, 3), np.float32); have = np.zeros(img.height, bool)
    for y in range(img.height):
        sel = m[y, cols, 0] > 0.99
        if sel.sum() >= 4: ref[y] = np.median(a[y, cols][sel], axis=0); have[y] = True
    ys = np.arange(img.height)
    for c in range(3): ref[~have, c] = np.interp(ys[~have], ys[have], ref[have, c])
    tgt = np.array([BACK[min(H - 1, int(y / k))] for y in range(img.height)], np.float32)
    f = tgt / np.maximum(ref, 1.0)
    near = np.clip(1.0 - np.abs(a - ref[:, None, :]).max(axis=2, keepdims=True) / 14.0, 0, 1)
    lum = a.mean(axis=2, keepdims=True) * np.array([0.97, 1.0, 1.06], np.float32)
    other = lum * (1 - near) + np.clip(a * f[:, None, :], 0, 255) * near
    out = a * (1 - m) + other * m
    return Image.fromarray((out + 0.5).astype(np.uint8), "RGB")

os.makedirs(dst, exist_ok=True)
jobs = sorted({(m.group(1), int(m.group(2))) for d in os.listdir(src) for m in [re.fullmatch(r"(light|dark)_lit_p(\d+)", d)] if m})
for skin, pg in jobs:
    sfx = f"_p{pg}" if pg > 0 else ""
    bdir, ldir = f"{src}/{skin}_base_p{pg}", f"{src}/{skin}_lit_p{pg}"
    if not os.path.exists(f"{bdir}/plate.png") or not os.path.exists(f"{ldir}/plate.png"): print("missing", skin, pg); continue
    lay = json.load(open(f"{laydir}/{skin}_p{pg}.json"))
    base = Image.open(f"{bdir}/plate.png").convert("RGB"); lit = Image.open(f"{ldir}/plate.png").convert("RGB")
    k = base.width / W
    if skin == "dark" and BACK: base = retint_back(base, lay)
    part = (lambda im: im.crop((0, round(BAND[0] * k), im.width, round((BAND[0] + BAND[1]) * k)))) if pg in BANDED else (lambda im: im)
    part(base).save(f"{dst}/plate_{skin}_base{sfx}.jpg", quality=90, optimize=True, progressive=False, subsampling=0)
    # lit: only the keys and the fader thumbs matter; the rest is black so the JPEG stays small
    rep = json.load(open(f"{ldir}/readout.json"))
    m = Image.new("L", lit.size, 0); d = ImageDraw.Draw(m)
    for x, y, w, h in rep["keys"]["rects"] + rep.get("thumbs", []):
        d.rectangle([int((x - 2) * k), int((y - 2) * k), int((x + w + 2) * k), int((y + h + 2) * k)], fill=255)
    part(Image.composite(lit, Image.new("RGB", lit.size, 0), m)).save(f"{dst}/plate_{skin}_lit{sfx}.jpg", quality=90, optimize=True, subsampling=0)
    # the sheen: what the glass reflects over a black screen, as light with alpha (the plugin draws the screen under it)
    a = np.asarray(base).astype(np.float32) / 255.0
    fm = Image.new("L", base.size, 0); d = ImageDraw.Draw(fm)
    for x, y, w, h, rad, glass in json.load(open(f"{bdir}/readout.json"))["faces"]:
        if glass: d.rounded_rectangle([x * k, y * k, (x + w) * k - 1, (y + h) * k - 1], radius=rad * k, fill=255)
    fmask = np.asarray(fm).astype(np.float32) / 255.0
    v = a.max(axis=2); floor = 0.06
    alpha = 0.6 * np.clip((v - floor) / (1.0 - floor), 0.0, 1.0) ** 1.4 * fmask   # kept light: the screens must stay readable
    rgb = np.where(v[..., None] > 1e-4, a / np.maximum(v[..., None], 1e-4), 0.0)
    rgba = np.dstack([rgb * (alpha[..., None] > 0), alpha])       # nothing where there's no glass, so the PNG packs small
    part(Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA")).save(f"{dst}/plate_{skin}_sheen{sfx}.png", optimize=True)
    print(skin + sfx, "sheen alpha max %.3f" % alpha.max())
tot = 0
for f in sorted(os.listdir(dst)):
    if f.startswith("plate_"): tot += os.path.getsize(os.path.join(dst, f))
print("assets %.1f MB" % (tot / 1e6))
