"""Render every page of a console in both skins, base and lit, with Blender (bpy): one console_scene.py run per plate.
python3 -I render_all.py <layouts dir> <renders dir> [--samples 48] [--scale 2]
layouts: <skin>_p<n>.json from the plugin (SK_LAYOUT); renders already done are skipped."""
import sys, os, re, subprocess, argparse, time
ap = argparse.ArgumentParser(); ap.add_argument("lay"); ap.add_argument("out")
ap.add_argument("--samples", type=int, default=48); ap.add_argument("--scale", type=float, default=2.0)
a = ap.parse_args()
here = os.path.dirname(os.path.abspath(__file__))
for f in sorted(os.listdir(a.lay)):
    m = re.fullmatch(r"(light|dark)_p(\d+)\.json", f)
    if not m: continue
    for mode in ("base", "lit"):
        od = os.path.join(a.out, f"{m.group(1)}_{mode}_p{m.group(2)}")
        if os.path.exists(os.path.join(od, "plate.png")): continue
        os.makedirs(od, exist_ok=True); t = time.time()
        r = subprocess.run([sys.executable, "-I", os.path.join(here, "console_scene.py"), "--layout", os.path.join(a.lay, f), "--out", od,
                            "--skin", m.group(1), "--plate", mode, "--samples", str(a.samples if mode == "base" else max(16, a.samples // 2)),
                            "--scale", str(a.scale)], capture_output=True, text=True)
        print(od, "ok" if r.returncode == 0 else "FAILED\n" + r.stderr[-2000:], "%.0fs" % (time.time() - t), flush=True)
