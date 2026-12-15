"""Wide, bold plates (PLATE_W=900 python3 export.py NAME): 900 x 2100 kit 2x px for a 219 x 500 bay (docs/SANCTUM_RERENDER.md).
Kristoff's ask (2026-12-14): bigger, brighter writing and controls that stand out. Each card is laid out again on the wider plate
with controls about 1.6x and writing about 2x; bold() sets the shared look and the floor: no writing under MIN (about 7 points
on screen), main labels LAB, the biggest control's label BIG. The centre line is x = 450.
The cards are in specs_wide_*.py (one file per batch); specs_wide.WIDE is all of them."""
from specs6 import finish, pt, knob_ticks
from specs16 import lamp

CX = 450
MIN, LAB, BIG = 30, 40, 46          # writing, kit 2x px (x 0.243 = design points on screen)

def bright(ink):
    """Brighter, warmer letters on a dark plate (a light plate keeps its dark ink)."""
    return tuple(0.35 * a + 0.65 * b for a, b in zip(ink, (0.90, 0.74, 0.44)))

def bold(d):
    """The shared bold look on a wide spec, then finish(): fonts, title block, default label sizes, a bigger IN / OUT switch,
    and the floor (every label at least MIN)."""
    d = dict(d)
    if sum(d["col"]) / 3 < 0.2 and not d.pop("keepink", False): d["ink"] = bright(d["ink"])
    d.setdefault("labelfont", "CinzelBold.ttf")
    for k, v in dict(tsize=92, ty=140, tspace=8, subsize=30, suby=214, trim1=262, trimext=90, makersize=26).items(): d.setdefault(k, v)
    toggles, sliders = [], []
    for c in d["controls"]:
        k = c["k"]
        if k == "knob" and c.get("label"): c.setdefault("lsize", BIG if c["r"] >= 90 else LAB); c.setdefault("ldy", 58)
        if k == "knob": c.setdefault("nsize", MIN); c.setdefault("gap", 13); c.setdefault("tl", 16)
        if k == "step": c.setdefault("lsize", LAB); c.setdefault("psize", MIN); c.setdefault("ldy", 60)
        if k in ("button", "lamp") and c.get("label"): c.setdefault("lsize", LAB - 4); c.setdefault("ldy", 80)
        if k == "toggle": c.setdefault("ts", 1.6); c["ud"] = False; c.setdefault("label", ""); toggles.append(c)
        if k in ("vslider", "hslider") and c.get("label"): sliders.append(c)
    s = finish(d)
    # finish() draws slider labels at a fixed small size: give them the label size
    fixed = {(c["label"], c["x"] if c["k"] == "vslider" else c.get("lx", c["x0"] - 62)) for c in sliders}
    s["labels"] = [(t[0], t[1], t[2], LAB if (t[0], t[1]) in fixed else t[3], *t[4:]) for t in s["labels"]]
    for c in toggles:
        g = 44 * c["ts"]
        s["labels"] += [(c.get("up", "IN"), c["x"], c["y"] - g, MIN), (c.get("dn", "OUT"), c["x"], c["y"] + g, MIN)]
    s["labels"] = [(t[0], t[1], t[2], max(t[3], MIN), *t[4:]) for t in s["labels"]]
    return s

def kn(x, y, r, style, v, label, **kw):
    return dict(k="knob", x=x, y=y, r=r, style=style, v=v, label=label, **kw)

