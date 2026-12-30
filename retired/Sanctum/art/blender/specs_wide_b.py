"""Wide, bold plates, batch B: APSE, SCROLL, SEAL, MEASURE, VIGIL. See wide.py."""
from wide import bold, kn, lamp, pt, CX, MIN, LAB, BIG

def move(spec, *places):
    """Hand-place words that finish() put round a switch: (text, x, y), each text once on the plate."""
    for t, x, y in places:
        i = [j for j, l in enumerate(spec["labels"]) if l[0] == t]; assert len(i) == 1, t
        spec["labels"][i[0]] = (t, x, y, *spec["labels"][i[0]][3:])

# ---------- APSE: seven vigil candles over one great decay dial (specs6: pids come from the labels) ----------
AX = [CX + 95 * (i - 3) for i in range(7)]                 # 165 ... 735
RY = 1340                                                  # the ROOM row
AH = [115, 129, 144, 154, 144, 129, 115]                   # candle heights (1.2x)
APSE = bold(dict(
    name="APSE", concept="The Candle Vigil", focal="one oversized decay dial under seven vigil candles that burn with the tail",
    mat="bone", col=(0.50, 0.47, 0.41), under=(0.20, 0.18, 0.16), inlaycol=(0.22, 0.21, 0.19), ink=(0.05, 0.045, 0.04), wear=0.5,
    tarncol=(0.18, 0.15, 0.11), grime=1.3, title="APSE", sub="REVERB", maker="CAPELLA NOCTIS · MMXXVI", sigil=("moon", CX, 316, 38),
    recess=[("arch", x - 33, x + 33, 420, 615, 33, 1.4) for x in AX],
    controls=[
        dict(k="candles", xs=AX, ytop=[600 - h for h in AH], ybase=600, w=33, lit=[1, 1, 1, 1, 0.75, 0.5, 0.0]),
        kn(CX, 872, 160, "porcelain", 0.48, "DECAY", ldy=54, lsize=52, nt=31, major=(0, 5, 10, 15, 20, 25, 30), gap=14, tl=12,
           nums=["0.2", "0.5", "1", "2", "4", "7", "10"], numr=70, nsize=34),
        # six rooms on a switch of their own row, the words spread round it (Kristoff: they crowded); placed by hand below
        dict(k="step", x=CX, y=RY, r=56, style="chicken_iron", pos=["CHAMBER", "HALL", "CATHEDRAL", "PLATE", "CRYPT", "FOREST"], span=250, v=2,
             label="ROOM", lr=136, psize=32, ldy=74),   # a shorter lever: at CHAMBER and FOREST it covered ROOM
        kn(150, 1580, 48, "pewter", 0.5, "SIZE"),
        kn(345, 1580, 48, "pewter", 0.3, "PRE"),
        kn(540, 1580, 48, "pewter", 0.65, "MIX"),
        dict(k="button", x=175, y=1790, r=45, style="pewter_key", lit=0.0, label="DUCK", ldy=66),
        kn(735, 1580, 56, "bone", 0.25, "SEANCE", ldy=50),
        dict(k="button", x=725, y=1790, r=45, style="pewter_key", lit=1.0, label="FREEZE", ldy=66, lamp=(0.6, 0.75, 1.0)),
        dict(k="toggle", x=CX, y=1790, v=1, up="IN", dn="OUT"),
    ]))


move(APSE, ("CHAMBER", CX - 200, RY + 100), ("HALL", CX - 215, RY - 45), ("CATHEDRAL", CX - 130, RY - 152),
     ("PLATE", CX + 100, RY - 152), ("CRYPT", CX + 210, RY - 45), ("FOREST", CX + 195, RY + 100))

# ---------- SCROLL: the reliquary reel (specs6: pids come from the labels) ----------
# The reliquary is 1.23x wider and as tall as before (sy=1): the plate needs its height for the bigger controls.
# x0 / x1 / sy also place the reliquary's fixed parts (tympanum, guides, tape, head, banner) once scene.reliquary reads them.
SCROLL = bold(dict(
    name="SCROLL", concept="The Reliquary Reel", focal="two turning reels behind glass in a pointed brass reliquary",
    mat="wood", col=(0.12, 0.065, 0.035), under=(0.08, 0.05, 0.03), inlaycol=(0.56, 0.39, 0.14), ink=(0.50, 0.34, 0.13), wear=0.6,
    title="", maker="SCRIPTORIUM · MMXXVI", trim1=1178, sigil=None,
    labels=[("TAPE", CX, 1141, 34)],
    recess=[("rect", 222, 480, 678, 956, 4, 3.0)],
    controls=[
        dict(k="reliquary", x0=180, x1=720, ys=480, r=324, ybot=990, fw=40, wx0=222, wx1=678, wbot=956, reels=[(333, 660, 96), (567, 660, 96)], head=(CX, 890),
             tymp=("ouroboros", CX, 390, 46), jewel=(CX, 105, 18), banner=(1020, 1104, "SCROLL"), sy=1.0),
        dict(k="step", x=175, y=1345, r=54, style="chicken_brass", pos=["7.5", "15", "30"], span=90, v=1, label="SPEED", lr=46, psize=32, ldy=78),
        kn(CX, 1337, 92, "walnut_brass", 0.45, "DRIVE", ldy=50),
        kn(725, 1345, 50, "brass_flute", 0.2, "HISS", ldy=82),
        *[dict(k="hslider", y=y, x0=330, x1=630, cw=56, ch=80, slot=24, style="brass_guide", v=v, label=n, lx=190) for y, v, n in
          zip((1560, 1650, 1740, 1830), (0.35, 0.2, 0.55, 0.4), ("WOW", "FLUTTER", "BUMP", "AGE"))],
        dict(k="toggle", x=765, y=1770, v=1, up="IN", dn="OUT"),
    ]))

# ---------- SEAL: the bound bar meter (specs6: pids come from the labels) ----------
SB = dict(x0=96, x1=256, y0=350, y1=1540, y_first=1496, pitch=56)        # the bar meter; segment i at y_first - i * pitch
SEAL = bold(dict(
    name="SEAL", concept="The Bound Seal", focal="a heavy iron bar meter chained at the crown and strapped at the foot",
    mat="brass", col=(0.27, 0.185, 0.075), under=(0.3, 0.2, 0.08), inlaycol=(0.12, 0.08, 0.04), ink=(0.03, 0.02, 0.01), keepink=True, wear=0.7, tarnish=0.5, grime=0.7,
    tarncol=(0.06, 0.05, 0.025), title="SEAL", sub="LIMITER", maker="SIGILLUM · MMXXVI", sigil=("padlock", 595, 392, 44), sigilkind="engrave",
    labels=[*[(n, SB["x1"] + 54, SB["y_first"] - SB["pitch"] * i, 34) for n, i in (("0", 0), ("3", 4), ("6", 8), ("10", 12), ("20", 19))],
            ("GR", (SB["x0"] + SB["x1"]) / 2, SB["y1"] + 52, 34)],
    recess=[("rect", SB["x0"], SB["y0"], SB["x1"], SB["y1"], 12, 1.6)],
    controls=[
        dict(k="chain", y=302, x0=58, x1=842, link=46),
        dict(k="barmeter", x0=SB["x0"], x1=SB["x1"], y0=SB["y0"], y1=SB["y1"], n=20, seg=(94, 40), y_first=SB["y_first"], pitch=SB["pitch"], lit=9),
        kn(595, 632, 105, "seal_wax", 0.4, "GAIN"),
        kn(595, 942, 72, "iron_knurl", 0.85, "CEILING"),
        kn(595, 1217, 64, "bakelite", 0.4, "RELEASE"),
        kn(595, 1456, 54, "bone", 0.25, "WAX"),
        dict(k="strap", y0=1625, y1=1705, buckle=700),
        dict(k="toggle", x=CX, y=1796, v=1, up="IN", dn="OUT"),
    ]))

# ---------- MEASURE: the measuring rod ----------
MY, M0, M1 = 480, 151, 712                                  # the rod's centre line and the rider's travel (-30 ... 0 LU)
MEASURE = bold(dict(
    name="MEASURE", tag="ms", mid=8, concept="The Measuring Rod", focal="a long bone rule across the plate with a brass rider that walks to the loudness",
    mat="enamel", col=(0.030, 0.034, 0.046), hammer=True, under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.46, 0.22), wear=0.8,
    title="MEASURE", tsize=84, sub="LOUDNESS", maker="REGULA SANCTA · MMXXVI", sigil=("rod", CX, 318, 34),
    labels=[("TARGET LUFS", CX, 624, MIN), ("GR", CX, 760, MIN), ("TRUE PEAK", 680, 1698, LAB)],
    controls=[
        # fs / fsu: the numerals on the rule, kit px (read by heroes.rod_image once it takes them; 18 / 14 before)
        dict(k="rod", x0=110, x1=790, y=MY, h=120, lo=-30, hi=0, m0=M0, m1=M1, targets=[-23, -18, -16, -14], red=-9, cw=62, v=0.0, fs=30, fsu=24,
             anim=dict(mode="move", dx=M1 - M0, dy=0, n=64, box=(M0 - 50, MY - 96, M1 + 50, MY + 104), src=("lufs", 0, -30, 0, 0))),
        lamp(CX, 712, ("mod", 0, 0, 3, 0), r=19),
        dict(k="step", x=215, y=1000, r=70, style="chicken_brass", pos=["-14", "-16", "-18", "-23"], span=120, v=2, label="TARGET", ldy=88, lr=56, psize=32, pid="lm_target"),
        kn(640, 995, 99, "brass_flute", 0.45, "GAIN", nums=["-12", "", "", "", "+24"], numr=76, tl=13, pid="lm_gain"),
        kn(165, 1320, 50, "iron_knurl", 0.9, "CEILING", pid="lm_ceil"),
        kn(CX, 1320, 50, "bakelite", 0.3, "RELEASE", pid="lm_rel"),
        kn(735, 1320, 50, "pewter", 0.3, "LOOK", pid="lm_look"),
        kn(215, 1590, 64, "bakelite_red", 0.0, "IRON", pid="lm_iron"),
        dict(k="toggle", x=680, y=1565, v=1, up="TP", dn="OFF", id="TP", pid="lm_tp"),
        dict(k="toggle", x=CX, y=1790, v=1, up="IN", dn="OUT", pid="lm_in"),
    ]))

# ---------- VIGIL: the lantern ----------
VIGIL = bold(dict(
    name="VIGIL", tag="vg", mid=9, concept="The Vigil Lantern", focal="a pierced iron lantern on a chain whose candle burns while the gate is open",
    mat="blackiron", col=(0.028, 0.026, 0.025), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.70, 0.52, 0.25), wear=0.9,
    tarncol=(0.08, 0.04, 0.015), title="VIGIL", sub="GATE", maker="CUSTODES NOCTIS · MMXXVI", sigil=("lantern", CX, 316, 34),
    controls=[
        dict(k="lantern", x=CX, y=546, w=250, h=388, cap=112, hook=370, cw=28, ch=162, lit=0.8),
        dict(k="glow", box=(300, 409, 600, 1033), feather=18, src=("mod", 0, 0, 1, 0), flicker=True, id="lantern"),
        kn(CX, 1215, 99, "iron_big", 0.4, "THRESHOLD", nums=["-80", "", "-40", "", "0"], numr=66, tl=13, pid="vg_thr"),
        kn(165, 1492, 50, "pewter", 0.5, "RANGE", pid="vg_range"),
        kn(CX, 1492, 50, "pewter", 0.35, "RELEASE", pid="vg_rel"),
        kn(735, 1492, 50, "bone", 0.0, "DARKEN", pid="vg_darken"),
        kn(CX, 1742, 58, "copper", 0.25, "KEY", pid="vg_key"),
        dict(k="toggle", x=735, y=1770, v=1, up="IN", dn="OUT", pid="vg_in"),
    ]))

CARDS = [APSE, SCROLL, SEAL, MEASURE, VIGIL]
