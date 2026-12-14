"""Wide, bold plates, batch D: COVENANT, SHEAR, WINGS, ABSOLVE, PILGRIM (slots 16, 18 to 21). See wide.py."""
from wide import bold, kn, lamp, pt, CX, MIN, LAB, BIG

# ---------- 16 COVENANT: the parchment window and the wax drop ----------
COVENANT = bold(dict(
    name="COVENANT", tag="cv", mid=16, concept="The Sealed Covenant", focal="a parchment meter in a brass frame, a drop of red wax swelling under it",
    mat="lacquer", col=(0.034, 0.021, 0.013), under=(0.06, 0.05, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.62, 0.46, 0.22), wear=0.7,
    title="COVENANT", tsize=76, sub="BUS COMPRESSOR", maker="FOEDUS · MMXXVI", sigil=("covenant", CX, 318, 34),
    recess=[("rect", 181, 407, 719, 764, 5, 1.6)],
    controls=[
        dict(k="meter", id="parch", style="rect", shape="rect", rect=(184, 410, 716, 761), border=32, pivot=(CX, 904), nl=419, a0=-40, a1=40, v=0.3,
             dial=dict(base=(0.66, 0.58, 0.42), ink=(0.10, 0.05, 0.02), lo=0, hi=20, curve=1, rs=340, numsize=32, numr=40,
                       marks=[(0, "0"), (1, "1"), (2, "2"), (4, "4"), (8, "8"), (20, "20")], minor=[0.5, 1.5, 3, 5, 6, 10, 14], red=8,
                       texts=[("GR", CX, 655, 36), ("dB", CX, 698, 30)], seed=16),
             pcap=0, src=("mod", 0, 0, 20, 1), flicker=False),
        dict(k="waxdrop", x=CX, y=821, r=39, v=0.5,
             anim=dict(mode="scale", s0=0.45, s1=1.15, n=24, box=(395, 803, 505, 956), src=("mod", 0, 0, 20, 1))),
        kn(CX, 1110, 96, "walnut_brass", 0.6, "THRESHOLD", nums=["-40", "", "-20", "", "0"], numr=58, tl=13, ldy=62, pid="cv_thr"),
        dict(k="step", x=185, y=1425, r=50, style="chicken_brass", pos=["1.5", "2", "4", "10"], span=130, v=1, label="RATIO", lr=46, pid="cv_ratio"),
        dict(k="step", x=CX, y=1425, r=50, style="chicken_brass", pos=[".1", ".3", "1", "3", "10", "30"], span=200, v=3, label="ATTACK", lr=46, pid="cv_attack"),
        dict(k="step", x=715, y=1425, r=50, style="chicken_brass", pos=[".1", ".3", ".6", "1.2", "A"], span=160, v=4, label="RELEASE", lr=46, pid="cv_release"),
        kn(190, 1690, 64, "pewter", 1.0, "MIX", pid="cv_mix"),
        dict(k="button", x=710, y=1690, r=48, style="bone_key", lit=0.0, label="OATH", lamp=(1.0, 0.12, 0.05), pid="cv_oath"),
        dict(k="toggle", x=CX, y=1790, v=1, up="IN", dn="OUT", pid="cv_in"),
    ]))

# ---------- 18 SHEAR: the crossed blades ----------
SHEAR = bold(dict(
    name="SHEAR", tag="sr", mid=18, concept="The Shears", focal="two crossed steel blades pinned by a red jewel that cracks with light when the peaks are cut",
    mat="enamel", col=(0.052, 0.052, 0.050), under=(0.06, 0.055, 0.05), inlaycol=(0.52, 0.36, 0.13), ink=(0.74, 0.68, 0.55), wear=0.75, grime=1.2,
    tarncol=(0.05, 0.045, 0.04), title="SHEAR", sub="CLIPPER", maker="TONSORES · MMXXVI", sigil=("shears", CX, 318, 36),
    labels=[("IN", 190, 785, MIN), ("OUT", 710, 785, MIN)],
    controls=[
        dict(k="blades", x=CX, y=670, len=345, angle=32),
        lamp(CX, 670, ("mod", 1, 0, 1, 0), col=(1.0, 0.10, 0.04), r=24, style="jewel"),
        lamp(190, 740, ("mod", 0, 0, 1, 0), col=(1.0, 0.55, 0.12), r=15),
        lamp(710, 740, ("mod", 2, 0, 1, 0), col=(1.0, 0.55, 0.12), r=15),
        # four edges on a switch of its own, the words spread wide
        dict(k="step", x=CX, y=988, r=64, style="chicken_iron", pos=["SOFT", "HARD", "TAPE", "GLASS"], span=150, v=0, label="EDGE", lr=95, ldy=74, pid="sr_type"),
        kn(170, 1260, 70, "iron_knurl", 0.33, "INPUT", pid="sr_input"),
        kn(CX, 1290, 90, "iron_knurl", 0.9, "CEILING", ldy=54, pid="sr_ceil"),
        kn(730, 1260, 70, "iron_knurl", 0.5, "OUTPUT", pid="sr_output"),
        kn(CX, 1560, 58, "bakelite_red", 0.0, "SHATTER", pid="sr_shatter"),
        dict(k="toggle", x=CX, y=1805, v=1, up="IN", dn="OUT", pid="sr_in"),
    ]))

# ---------- 19 WINGS: two wing meters ----------
WG_DIAL = dict(base=(0.58, 0.52, 0.40), ink=(0.10, 0.07, 0.04), curve=0, rs=218, numsize=32, numr=34, red=None)
WINGS = bold(dict(
    name="WINGS", tag="wg", mid=19, concept="The Spread Wings", focal="two fan-shaped meters spread like wings from one heart",
    mat="lacquer", col=(0.008, 0.028, 0.030), under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14), ink=(0.62, 0.55, 0.40), wear=0.7,
    title="WINGS", sub="STEREO", maker="ALAE · MMXXVI", sigil=("wings", CX, 316, 36),
    controls=[
        dict(k="meter", id="left", style="fan", shape="fan", zf=0.25, nz=0.42, nw=6.0, ncol="blackiron", pivot=(433, 705), fan=(48, 297, -88, -6), nl=274, a0=-82, a1=-12, v=0.8,
             dial=dict(WG_DIAL, lo=-1, hi=1, marks=[(-1, "-1"), (0, "0"), (1, "+1")], minor=[-0.75, -0.5, -0.25, 0.25, 0.5, 0.75],
                       texts=[("PHASE", 300, 621, 32)], seed=19), pcap=16, src=("mod", 0, -1, 1, 0), flicker=False),
        dict(k="meter", id="right", style="fan", shape="fan", zf=0.25, nz=0.42, nw=6.0, ncol="blackiron", pivot=(467, 705), fan=(48, 297, 6, 88), nl=274, a0=12, a1=82, v=0.2,
             dial=dict(WG_DIAL, lo=0, hi=1, marks=[(0, "0"), (0.5, ""), (1, "1")], minor=[0.25, 0.75],
                       texts=[("FLAP", 600, 621, 32)], seed=20), pcap=16, src=("mod", 1, 0, 1, 0), flicker=False),
        kn(CX, 990, 99, "iron_knurl", 0.5, "WIDTH", nums=["0", "", "100", "", "200"], numr=76, tl=13, ldy=62, pid="wg_width"),
        kn(165, 1310, 58, "bakelite", 0.0, "BASS", pid="wg_bass"),
        kn(CX, 1310, 58, "pewter", 0.15, "RATE", pid="wg_rate"),
        kn(735, 1310, 58, "bone", 0.0, "FLAP", pid="wg_flap"),
        dict(k="button", x=CX, y=1555, r=48, style="pewter_key", lit=0.0, label="MONO", pid="wg_mono"),
        dict(k="toggle", x=CX, y=1795, v=1, up="IN", dn="OUT", pid="wg_in"),
    ]))

# ---------- 20 ABSOLVE: the confession board ----------
AB_BOX_W = (130, 400, 770, 820)
def _board_lamps_w():
    out = []; x0, y0, x1, y1 = AB_BOX_W
    for i in range(16):
        for j in range(4):
            r = 3 - j; col = (1.0, 0.45, 0.08) if r < 2 else (1.0, 0.16, 0.05) if r == 2 else (1.0, 0.06, 0.03)
            out.append(lamp(x0 + (x1 - x0) * (i + 0.5) / 16, y0 + (y1 - y0) * (j + 0.5) / 4, ("cut", i, 3 * r, 3 * r + 3, 0), col=col, r=12))
    return out
ABSOLVE = bold(dict(
    name="ABSOLVE", tag="ab", mid=20, concept="The Confession Board", focal="a brass board of sixty-four lamps, sixteen bands of sins confessed",
    mat="wood", col=(0.040, 0.028, 0.022), under=(0.05, 0.04, 0.03), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.45, 0.22), wear=0.6,
    title="ABSOLVE", tsize=84, sub="RESONANCE", maker="POENITENTIARIA · MMXXVI", sigil=("dove", CX, 316, 36),
    labels=[("LOW", 175, 910, MIN), ("HIGH", 725, 910, MIN), ("dB CUT", CX, 910, MIN)],
    controls=[
        dict(k="board", box=AB_BOX_W, cols=16),
        *_board_lamps_w(),
        kn(CX, 1125, 96, "walnut_brass", 0.4, "DEPTH", nums=["0", "", "50", "", "100"], numr=76, tl=13, ldy=62, pid="ab_depth"),
        kn(170, 1615, 58, "pewter", 0.5, "SPEED", pid="ab_speed"),
        # the four focus words on a switch of their own row
        dict(k="step", x=CX, y=1478, r=62, style="chicken_bone", pos=["FULL", "LOW", "MID", "HIGH"], span=200, v=0, label="FOCUS", lr=100, ldy=95, pid="ab_focus"),
        kn(730, 1615, 58, "pewter", 0.5, "SHARP", pid="ab_sharp"),
        dict(k="toggle", x=CX, y=1795, v=1, up="IN", dn="OUT", pid="ab_in"),
    ]))

# ---------- 21 PILGRIM: the road and the lantern ----------
PILGRIM = bold(dict(
    name="PILGRIM", tag="pg", mid=21, concept="The Pilgrim's Road", focal="a cobbled road running to a star, a small lantern walking away down it with distance",
    mat="enamel", col=(0.050, 0.035, 0.017), under=(0.06, 0.05, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.62, 0.50, 0.30), wear=0.75,
    title="PILGRIM", tsize=84, sub="DISTANCE", maker="PEREGRINI · MMXXVI", sigil=("pilgrim", CX, 316, 34),
    controls=[
        dict(k="road", x=CX, yv=450, ybot=1015, wb=520, lantern=(CX, 967),
             anim=dict(mode="move", dx=0, dy=-480, s1=0.32, n=32, box=(380, 425, 520, 990), src=("mod", 0, 0, 1, 0))),
        kn(CX, 1190, 100, "iron_knurl", 0.0, "DISTANCE", nums=["NEAR", "", "", "", "FAR"], numr=85, tl=13, ldy=92, pid="pg_distance"),
        kn(175, 1450, 62, "pewter", 0.5, "AIR", pid="pg_air"),
        kn(725, 1450, 62, "bone", 0.0, "WANDER", pid="pg_wander"),
        dict(k="hslider", y=1660, x0=320, x1=750, cw=60, ch=76, slot=24, style="brass_guide", v=0.5, label="SIDE", lx=190, pid="pg_side"),
        dict(k="toggle", x=CX, y=1805, v=1, up="IN", dn="OUT", pid="pg_in"),
    ]))

CARDS = [COVENANT, SHEAR, WINGS, ABSOLVE, PILGRIM]
