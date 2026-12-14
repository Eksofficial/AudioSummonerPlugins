"""Quick look at any faceplate: python3.13 preview.py NAME [spp=32] [scale=25]"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import scene as SC, heroes, specs6, specs16
heroes.register()
name = sys.argv[1]; spp = int(sys.argv[2]) if len(sys.argv) > 2 else 32; scale = int(sys.argv[3]) if len(sys.argv) > 3 else 25
spec = [s for s in specs6.SIX + specs16.FIFTEEN if s["name"] == name][0]
SC.reset(); SC.build(spec)
SC.render(f"/tmp/bl/pv_{name.lower()}_{scale}.png", spp, scale)
