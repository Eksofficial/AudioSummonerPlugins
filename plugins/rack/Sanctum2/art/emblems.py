"""Sanctum 2's emblems: the first Sanctum's sigils (retired/Sanctum/art/sigils.py) as white shapes, 240 x 240, which the window tints.
python3 art/emblems.py        (needs numpy, scipy and Pillow; writes Assets/sg_<name>.png)"""
import inspect, os, sys
import numpy as np
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__)); sys.dont_write_bytecode = True; sys.path.insert(0, os.path.join(here, "../../../../retired/Sanctum/art"))
import sigils as G, sart as S
RNG = [c for n, c in vars(S).items() if inspect.isclass(c) and "ng" in n][0]
for k in "veil mandorla grille scales irons bell moon rod lantern padlock anvil lyre arches sunleaf shackle covenant ouroboros shears wings dove pilgrim eye".split():
    m, _ = G.sigil_mask(k, 240, 240, 120, 120, 78, RNG(3))
    im = Image.new("RGBA", (240, 240), (255, 255, 255, 0)); im.putalpha(Image.fromarray((np.clip(m, 0, 1) * 255).astype("u1"))); im.save(os.path.join(here, "../Assets/sg_%s.png" % k), optimize=True)
