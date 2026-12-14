"""Wide plates (PLATE_W=900 python3 export.py NAME): the same cards, 900 x 2100 kit 2x px, writing about 1.5x and controls about 1.4x
(docs/SANCTUM_RERENDER.md). One spec per card as it is converted; the centre line is x = 450."""
from specs6 import finish
from specs16 import lamp

VEIL = finish(dict(
    name="VEIL", tag="vl", mid=1, concept="The Shroud Window", focal="a velvet shroud parted behind a slit window, a ghost light behind it",
    mat="lacquer", col=(0.024, 0.014, 0.026), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.58, 0.44, 0.22), wear=0.7,
    title="VEIL", tsize=88, sub="FILTER", subsize=28, maker="SODALITAS VELI \u00b7 MMXXVI", makersize=24, sigil=("veil", 450, 282, 40),
    labels=[("HEAT", 450, 1604, 21)],
    recess=[("rect", 316, 396, 584, 964, 70, 5.0)],
    controls=[
        dict(k="shroud", x0=330, x1=570, ys=470, ybot=960, fw=36, lit=0.6, shutters=[(470, 512), (912, 956)]),
        dict(k="glow", box=(280, 380, 620, 1000), feather=10, src=("mod", 1, 0, 0.5, 0), flicker=True, id="ghost"),
        dict(k="knob", x=190, y=1220, r=76, style="iron_knurl", v=0.25, label="HIGH PASS", lsize=30, ldy=50, nums=["20", "", "", "", "1k"], numr=52, nsize=21, pid="vl_hp"),
        dict(k="step", x=450, y=1220, r=50, style="chicken_brass", pos=["12", "24", "48"], span=90, v=1, label="SLOPE", lsize=30, ldy=88, lr=48, psize=24, pid="vl_slope"),
        dict(k="knob", x=710, y=1220, r=76, style="iron_knurl", v=0.7, label="LOW PASS", lsize=30, ldy=50, nums=["1k", "", "", "", "20k"], numr=52, nsize=21, pid="vl_lp"),
        dict(k="knob", x=190, y=1580, r=54, style="bakelite_red", v=0.2, label="DRIVE", lsize=30, ldy=50, pid="vl_drive"),
        lamp(450, 1560, ("mod", 0, 0, 0.3, 0), col=(1.0, 0.35, 0.05), r=19, style="ember"),
        dict(k="knob", x=710, y=1580, r=58, style="bone", v=0.15, label="HAUNT", lsize=30, ldy=50, pid="vl_haunt"),
        dict(k="toggle", x=450, y=1840, tr=28, v=1, up="IN", dn="OUT", pid="vl_in"),
    ]))

WIDE = [VEIL]
