"""Wide, bold plates, batch A: VEIL, LITANY, HUSH, BINDING, BRAND, UNDERTOW (slots 1 to 6). See wide.py."""
from wide import bold, kn, lamp, pt, CX, MIN, LAB, BIG

VEIL = bold(dict(
    name="VEIL", tag="vl", mid=1, concept="The Shroud Window", focal="a velvet shroud parted behind a slit window, a ghost light behind it",
    mat="lacquer", col=(0.024, 0.014, 0.026), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.58, 0.44, 0.22), wear=0.7,
    title="VEIL", sub="FILTER", maker="SODALITAS VELI · MMXXVI", sigil=("veil", CX, 316, 38),
    labels=[("HEAT", CX, 1500, MIN)],
    recess=[("rect", 376, 396, 524, 964, 70, 5.0)],
    controls=[
        dict(k="shroud", x0=380, x1=520, ys=470, ybot=960, fw=30, lit=0.6, shutters=[(470, 512), (912, 956)]),
        dict(k="glow", box=(340, 380, 560, 1000), feather=10, src=("mod", 1, 0, 0.5, 0), flicker=True, id="ghost"),
        kn(190, 1150, 83, "iron_knurl", 0.25, "HIGH PASS", nums=["20", "", "", "", "1k"], numr=68, pid="vl_hp"),
        dict(k="step", x=CX, y=1150, r=54, style="chicken_brass", pos=["12", "24", "48"], span=90, v=1, label="SLOPE", ldy=84, lr=50, pid="vl_slope"),
        kn(710, 1150, 83, "iron_knurl", 0.7, "LOW PASS", nums=["1k", "", "", "", "20k"], numr=68, pid="vl_lp"),
        kn(175, 1450, 58, "bakelite_red", 0.2, "DRIVE", pid="vl_drive"),
        lamp(CX, 1440, ("mod", 0, 0, 0.3, 0), col=(1.0, 0.35, 0.05), r=20, style="ember"),
        kn(725, 1450, 64, "bone", 0.15, "HAUNT", pid="vl_haunt"),
        dict(k="toggle", x=CX, y=1760, v=1, up="IN", dn="OUT", pid="vl_in"),
    ]))

LX = [165, 355, 545, 735]
LITANY = bold(dict(
    name="LITANY", concept="The Tablets of the Litany", focal="four bone tablets that rise and fall under an all-seeing eye",
    mat="lacquer", col=(0.075, 0.011, 0.009), under=(0.06, 0.05, 0.045), inlaycol=(0.58, 0.40, 0.14), ink=(0.60, 0.44, 0.20), wear=0.75,
    title="LITANY", sub="EQUALISER", maker="SCHOLA OCULI · MMXXVI", sigil=("mandorla", CX, 330, 52),
    labels=[("+12", 62, 700, MIN), ("0", 62, 985, MIN), ("-12", 62, 1270, MIN), ("BELL", 120, 1478, MIN), ("SHELF", 282, 1478, MIN)],
    inlay_lines=[([(100, 985), (800, 985)], 2.4)],
    controls=[
        # each band's frequency, labelled with its range (Kristoff: one label for four knobs was unclear)
        *[dict(k="knob", x=x, y=470, r=45, style="brass_flute", v=v, ticks=True, nt=9, major=(0, 4, 8), gap=9, tl=10, label=t, ldy=44, lsize=MIN, pid=p)
          for x, v, t, p in zip(LX, (0.7, 0.55, 0.35, 0.2), ("2K-20K", "500-8K", "100-1K", "20-300"), ("eq_hf", "eq_pf", "eq_bf", "eq_lf"))],
        *[dict(k="vslider", x=x, y0=700, y1=1240, cw=98, ch=146, style="bone_tablet", v=v, label=n, ly=1378, slot=30, nt=13) for x, v, n in
          zip(LX, (0.62, 0.45, 0.56, 0.7), ("HIGH", "PRES.", "BODY", "LOW"))],
        dict(k="step", x=200, y=1560, r=54, style="chicken_brass", pos=["", ""], span=70, v=0, label="SHAPE", lr=44, ldy=70),
        dict(k="lamp", x=CX, y=1545, r=18, col=(1.0, 0.55, 0.12), lit=0.8, style="dome"),
        kn(700, 1560, 64, "bone", 0.35, "SWING"),
        dict(k="toggle", x=CX, y=1770, v=1, up="IN", dn="OUT"),
    ]))

HUSH = bold(dict(
    name="HUSH", tag="hs", mid=3, concept="The Confessional Grille", focal="a pierced brass grille with a lamp behind it that brightens as the esses are cut",
    mat="wood", col=(0.055, 0.030, 0.017), under=(0.05, 0.032, 0.022), inlaycol=(0.56, 0.39, 0.14), ink=(0.52, 0.36, 0.14), wear=0.6,
    title="HUSH", sub="DE-ESSER", maker="SIGILLUM CONFESSIONIS · MMXXVI", sigil=("grille", CX, 316, 34),
    recess=[("disc", CX, 650, 176, 2.6)],
    controls=[
        dict(k="grille", x=CX, y=650, r=205, rim=30, pitch=34, lit=0.7),
        dict(k="glow", box=(274, 474, 626, 826), feather=14, disc=True, src=("mod", 0, 0, 12, 0), id="grille"),
        kn(CX, 1085, 99, "walnut_brass", 0.42, "FREQUENCY", ldy=62, nums=["3k", "", "6k", "", "12k"], numr=76, nt=21, major=(0, 5, 10, 15, 20), tl=13, pid="hs_freq"),
        kn(200, 1420, 64, "pewter", 0.45, "AMOUNT", pid="hs_amt"),
        kn(700, 1420, 64, "bone", 0.1, "MERCY", pid="hs_mercy"),
        dict(k="button", x=220, y=1665, r=48, style="bone_key", lit=1.0, label="AUTO", pid="hs_auto"),
        dict(k="button", x=680, y=1665, r=48, style="pewter_key", lit=0.0, label="LISTEN", lamp=(0.6, 0.75, 1.0), pid="hs_listen"),
        dict(k="toggle", x=CX, y=1760, v=1, up="IN", dn="OUT", pid="hs_in"),
    ]))

BINDING = bold(dict(
    name="BINDING", concept="The Penitent's Scale", focal="a trembling needle that weighs the sin, crowned by ten Guilt lamps",
    mat="enamel", col=(0.020, 0.034, 0.026), hammer=True, under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14),
    ink=(0.62, 0.47, 0.22), wear=0.8, title="BINDING", sub="COMPRESSOR", maker="ORDO PONDERIS · MMXXVI", sigil=("scales", CX, 322, 42),
    labels=[("GUILT", CX, 398, MIN)],
    recess=[("disc", CX, 680, 182, 1.2)],
    controls=[
        dict(k="vu", x=CX, y=680, r=215, face=172, pivot=(CX, 810), nl=214, v=0.42, face_col="bone", scale="gr"),
        *[dict(k="lamp", x=pt(CX, 680, 252, a)[0], y=pt(CX, 680, 252, a)[1], r=13, col=(1.0, 0.16, 0.05), lit=0.0 if i > 3 else 1.0 - 0.18 * i, style="dome")
          for i, a in enumerate([-64 + 128 * j / 9 for j in range(10)])],
        dict(k="step", x=215, y=1090, r=64, style="chicken_bone", pos=["OPTO", "VCA", "FET", "GLUE"], span=120, v=0, label="CHARACTER", lr=76, ldy=90),
        kn(655, 1085, 99, "iron_knurl", 0.55, "THRESHOLD", nums=["-40", "", "-20", "", "0"], numr=58, nt=21, major=(0, 5, 10, 15, 20), tl=13, ldy=62),
        kn(165, 1405, 50, "bakelite", 0.3, "ATTACK"),
        kn(450, 1405, 50, "bakelite", 0.6, "RELEASE"),
        kn(735, 1405, 50, "bakelite_red", 0.2, "TREMBLE"),
        dict(k="vslider", x=165, y0=1595, y1=1720, cw=80, ch=84, slot=29, style="iron_fader", v=0.35, label="RATIO", ly=1862),   # a shorter track and smaller cap: at its ends the cap (and its stem) covered ATTACK above and RATIO below
        dict(k="vslider", x=370, y0=1595, y1=1720, cw=80, ch=84, slot=29, style="iron_fader", v=0.6, label="MAKEUP", ly=1862),
        dict(k="button", x=590, y=1600, r=48, style="bone_key", lit=1.0, label="AUTO"),
        dict(k="button", x=770, y=1600, r=48, style="bone_key", lit=0.0, label="SC HP"),
        dict(k="toggle", x=680, y=1805, v=1, up="IN", dn="OUT"),
    ]))

BRAND = bold(dict(
    name="BRAND", concept="The Branding Iron", focal="one great drive knob under a riveted iron hood with two ember lamps",
    mat="blackiron", col=(0.030, 0.027, 0.025), under=(0.05, 0.045, 0.04), inlaycol=(0.52, 0.27, 0.12), ink=(0.78, 0.40, 0.15), wear=0.9,
    tarncol=(0.10, 0.04, 0.015), title="BRAND", sub="SATURATOR", maker="FERRUM SACRUM · MMXXVI", sigil=("irons", CX, 316, 40),
    labels=[("HEAT", 160, 905, MIN), ("FED", 740, 905, MIN)],
    controls=[
        dict(k="hood", x=CX, y=660, r0=165, r1=225, a0=-110, a1=110, h=5.0, rivets=24),
        kn(CX, 660, 140, "iron_big", 0.62, "DRIVE", ldy=160, ticks=False),   # DRIVE a little lower, clear of the 4 and 6
        dict(k="lamp", x=160, y=855, r=19, col=(1.0, 0.35, 0.05), lit=1.0, style="ember"),
        dict(k="lamp", x=740, y=855, r=19, col=(1.0, 0.35, 0.05), lit=0.35, style="ember"),
        # six types round a switch of its own across the plate, the words spread over 250 degrees (Kristoff: they crowded)
        dict(k="step", x=CX, y=1215, r=62, style="chicken_iron", pos=["TAPE", "TUBE", "IRON", "DIODE", "FOLD", "RUST"], span=250, v=2, label="TYPE", lr=150, ldy=120),   # TYPE below the lever's tail; the words further out, clear of the long lever at TAPE and RUST
        dict(k="step", x=200, y=1500, r=44, style="chicken_copper", pos=["DARK", "", "", "", "", "", "", "", "", "", "BRIGHT"], span=110, v=6, label="TONE", lr=56, ldy=82),   # DARK and BRIGHT above the lever's ends: spread wide they ran off the plate and into MIX
        kn(CX, 1500, 58, "copper", 0.7, "MIX"),
        kn(735, 1500, 58, "copper", 0.3, "HUNGER"),
        dict(k="button", x=230, y=1730, r=48, style="iron_key", lit=1.0, label="AUTO GAIN", lamp=(1.0, 0.4, 0.08)),
        dict(k="toggle", x=670, y=1755, v=1, up="IN", dn="OUT"),
    ]))
for i, n in enumerate(["0", "2", "4", "6", "8", "10"]):
    a = 180 + 70 - 140 * i / 5
    BRAND["labels"].append((n, *pt(CX, 660, 285 if i in (0, 5) else 262, a), MIN))   # 0 and 10 further out, clear of the hood's feet
    BRAND["engrave_lines"].append(([pt(CX, 660, 232, a), pt(CX, 660, 244, a)], 3.0))

UNDERTOW = bold(dict(
    name="UNDERTOW", tag="un", mid=6, concept="The Drowned Bell", focal="a bolted porthole with a needle swinging over black-green water",
    mat="iron", col=(0.032, 0.048, 0.046), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.56, 0.50, 0.38), wear=0.8,
    tarncol=(0.05, 0.09, 0.07), title="UNDERTOW", tsize=80, sub="LOW END", maker="CAMPANA SUBMERSA · MMXXVI", sigil=("bell", CX, 316, 36),
    labels=[("SUB", CX, 990, MIN)],
    recess=[("disc", CX, 660, 205, 1.2)],
    controls=[
        dict(k="meter", id="sea", style="porthole", x=CX, y=660, r=258, face=198, bolts=8, pivot=(CX, 772), nl=234, a0=-50, a1=50, v=0.5,
             dial=dict(base=(0.045, 0.085, 0.075), ink=(0.66, 0.60, 0.44), redc=(0.45, 0.06, 0.03), lo=-12, hi=12, curve=0, rs=192,
                       marks=[(-12, "-12"), (-6, "-6"), (0, "0"), (6, "+6"), (12, "+12")], minor=list(range(-12, 13)), red=6,
                       texts=[("dB", CX, 650, 24), ("CAMPANA", CX, 820, 18)], fox=0.15, seed=12),
             emit=0.6, ncol="bone", pcapmat="brass_dark", src=("mod", 0, -12, 12, 0), flicker=True),
        lamp(CX, 945, ("mod", 1, 0, 1, 0), col=(0.15, 0.8, 0.65), r=18),
        kn(CX, 1200, 100, "iron_big", 0.4, "WEIGHT", nums=["-", "", "0", "", "+"], numr=56, pid="un_weight"),
        kn(165, 1500, 58, "copper", 0.3, "TUNE", pid="un_tune"),
        kn(CX, 1500, 58, "pewter", 0.2, "ROOM", pid="un_room"),
        kn(735, 1500, 58, "bakelite", 0.1, "PULL", pid="un_pull"),
        dict(k="toggle", x=CX, y=1760, v=1, up="IN", dn="OUT", pid="un_in"),
    ]))

CARDS = [VEIL, LITANY, HUSH, BINDING, BRAND, UNDERTOW]
