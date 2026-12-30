"""Blender's renders (window.py OUT) into Assets/: a little bloom round what is lit, the knob's steps cut to a disc, JPEGs for the window."""
import sys, os, numpy as np
from PIL import Image, ImageFilter
src = sys.argv[1]; dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets")
base = Image.open(src + "/base.png").convert("RGB"); lit = Image.open(src + "/lit.png").convert("RGB")
if lit.size != base.size: lit = lit.resize(base.size, Image.LANCZOS)
b = np.asarray(base).astype("f4"); l = np.asarray(lit).astype("f4")
add = np.clip(l - b, 0, 255); warm = np.clip(add[..., 0:1] - 0.72 * add[..., 2:3] - 40, 0, 255) / 255.0      # the ember lights only, not the keys
def blur(a, r): return np.stack([np.asarray(Image.fromarray(a[..., k].clip(0, 255).astype("u1")).filter(ImageFilter.GaussianBlur(r))).astype("f4") for k in range(3)], -1)
s = base.size[0] / 1200
hot = np.repeat(warm, 3, -1) * np.array([255, 96, 34], "f4")
glow = blur(hot, 3.0 * s) * 0.55 + blur(hot, 8.0 * s) * 0.65
out = 255 - (255 - l) * (1 - glow / 255 * 0.8)
base.save(dst + "/win_base.jpg", quality=93, subsampling=0); Image.fromarray(out.clip(0, 255).astype("u1")).save(dst + "/win_lit.jpg", quality=93, subsampling=0)
if os.path.exists(src + "/knob8.png"):
    ks = [Image.open(src + "/knob%d.png" % i).convert("RGBA") for i in range(9)]; n = ks[0].width; q = n / 104.0
    yy, xx = np.mgrid[0:n, 0:n]; rr = np.hypot(xx - n / 2 + .5, yy - n / 2 + .5); a = np.clip((44.6 * q - rr) / 1.5 + 0.5, 0, 1)
    strip = Image.new("RGBA", (n, n * 9))
    for i, k in enumerate(ks): z = np.asarray(k).copy(); z[..., 3] = (a * 255).astype("u1"); strip.paste(Image.fromarray(z), (0, n * i))
    strip.save(dst + "/win_knob.png", optimize=True)
def bright(im, k):
    z = np.asarray(im.convert("RGBA")).astype("f4"); z[..., :3] = np.clip(z[..., :3] * k, 0, 255); return Image.fromarray(z.astype("u1"))
for a, z in (("pointer", "win_pointer"), ("stud", "win_stud"), ("dot_off", "win_dot_off"), ("dot_on", "win_dot_on")):
    if os.path.exists(src + "/" + a + ".png"): bright(Image.open(src + "/" + a + ".png"), 1.7 if a == "stud" else 1.0).save(dst + "/" + z + ".png", optimize=True)
