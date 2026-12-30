"""Quick look at any faceplate: [PLATE_W=900] python3.13 preview.py NAME [spp=32] [scale=25] (written to $PREVIEW_DIR, default /tmp/bl)"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import scene as SC, heroes, specs6, specs16, maps as M
heroes.register()
name = sys.argv[1]; spp = int(sys.argv[2]) if len(sys.argv) > 2 else 32; scale = int(sys.argv[3]) if len(sys.argv) > 3 else 25
if M.PW != 600: import specs_wide; pool = specs_wide.WIDE
else: pool = specs6.SIX + specs16.FIFTEEN
spec = [s for s in pool if s["name"] == name][0]
out = os.environ.get("PREVIEW_DIR", "/tmp/bl"); os.makedirs(out, exist_ok=True)
SC.reset(); SC.build(spec)
SC.render(os.path.join(out, f"pv_{name.lower()}_{M.PW}_{scale}.png"), spp, scale)
