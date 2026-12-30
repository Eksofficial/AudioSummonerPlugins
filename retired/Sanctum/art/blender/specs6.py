"""The six redesigned faceplates for approval. Positions are kit 2x pixels (600 x 2100), y down.
Each spec carries the plate's material and engraving (for maps.py) and its controls and hero pieces (for scene.py)."""
import math
PW, PH = 600, 2100

def pt(x, y, R, a):            # angle in degrees clockwise from 12 o'clock
    t = math.radians(a); return (x + R * math.sin(t), y - R * math.cos(t))

def knob_ticks(x, y, r, n=11, a0=-135, a1=135, l=10, gap=8, w=2.2, major=None):
    out = []
    for i in range(n):
        a = a0 + (a1 - a0) * i / (n - 1); ll = l * (1.6 if major and i in major else 1)
        out.append(([pt(x, y, r + gap, a), pt(x, y, r + gap + ll, a)], w))
    return out

def finish(s):
    """Derive labels, tick engraving, slot recesses and the tarnish list from the controls."""
    s.setdefault("labels", []); s.setdefault("engrave_lines", []); s.setdefault("recess", []); s.setdefault("ctl", [])
    s.setdefault("inlay_lines", []); s.setdefault("inlay_discs", [])
    for c in s["controls"]:
        k = c["k"]
        if k == "knob":
            x, y, r = c["x"], c["y"], c["r"]
            if c.get("ticks", True): s["engrave_lines"] += knob_ticks(x, y, r, c.get("nt", 11), major=c.get("major", (0, 5, 10)), gap=c.get("gap", 8), l=c.get("tl", 10))
            for i, t in enumerate(c.get("nums", [])):
                n = len(c["nums"]); a = -135 + 270 * i / (n - 1)
                s["labels"].append((t, *pt(x, y, r + c.get("numr", 34), a), c.get("nsize", 16)))
            if c.get("label"): s["labels"].append((c["label"], x, y + r + c.get("ldy", 34), c.get("lsize", 21 if r > 35 else 19)))
            s["ctl"].append((x, y, r))
        elif k == "step":
            x, y, r = c["x"], c["y"], c["r"]; P = c["pos"]; sp = c.get("span", 120); n = len(P)
            for i, t in enumerate(P):
                a = -sp / 2 + sp * i / max(n - 1, 1) + c.get("rot", 0)
                s["engrave_lines"].append(([pt(x, y, r + 7, a), pt(x, y, r + 17, a)], 2.6))
                if t: s["labels"].append((t, *pt(x, y, r + (c.get("lralt") if c.get("lralt") and i % 2 else c.get("lr", 38)), a), c.get("psize", 16)))
            s["engrave_lines"].append(([pt(x, y, r + 4, a_) for a_ in [(-sp / 2 + sp * j / 24 + c.get("rot", 0)) for j in range(25)]], 1.4))
            if c.get("label"): s["labels"].append((c["label"], x, y + r + c.get("ldy", 36), c.get("lsize", 19)))
            s["ctl"].append((x, y, r))
        elif k == "vslider":
            x, y0, y1 = c["x"], c["y0"], c["y1"]; w = c.get("slot", 18)
            s["recess"].append(("rect", x - w / 2, y0 - 6, x + w / 2, y1 + 6, w / 2, 2.0))
            s["engrave_lines"].append(([(x - w / 2 - 6, y0 - 12), (x + w / 2 + 6, y0 - 12), (x + w / 2 + 6, y1 + 12), (x - w / 2 - 6, y1 + 12), (x - w / 2 - 6, y0 - 12)], 1.4))
            for i in range(c.get("nt", 9)):
                yy = y0 + (y1 - y0) * i / (c.get("nt", 9) - 1); ll = 14 if i % 4 == 0 else 8
                s["engrave_lines"].append(([(x + w / 2 + 12, yy), (x + w / 2 + 12 + ll, yy)], 1.8))
            if c.get("label"): s["labels"].append((c["label"], x, c.get("ly", y1 + 50), 19))
            s["ctl"].append((x, y0 + (1 - c.get("v", 0.5)) * (y1 - y0), 30))
        elif k == "hslider":
            y, x0, x1 = c["y"], c["x0"], c["x1"]; w = c.get("slot", 16)
            s["recess"].append(("rect", x0 - 6, y - w / 2, x1 + 6, y + w / 2, w / 2, 2.0))
            for i in range(c.get("nt", 9)):
                xx = x0 + (x1 - x0) * i / (c.get("nt", 9) - 1); ll = 12 if i % 4 == 0 else 7
                s["engrave_lines"].append(([(xx, y - w / 2 - 10), (xx, y - w / 2 - 10 - ll)], 1.8))
            if c.get("label"): s["labels"].append((c["label"], c.get("lx", x0 - 62), y + 1, 17))
            s["ctl"].append((x0 + c.get("v", 0.5) * (x1 - x0), y, 24))
        elif k in ("toggle", "button", "lamp"):
            if c.get("label"): s["labels"].append((c["label"], c["x"] + c.get("ldx", 0), c["y"] + c.get("ldy", 46), c.get("lsize", 17)))
            if k == "toggle":
                s["labels"] += [(c.get("up", "ON"), c["x"], c["y"] - 44, 14), (c.get("dn", "OFF"), c["x"], c["y"] + 44, 14)] if c.get("ud", True) else []
            s["ctl"].append((c["x"], c["y"], c.get("r", 20)))
    return s

BINDING = finish(dict(
    name="BINDING", concept="The Penitent's Scale", focal="a trembling needle that weighs the sin, crowned by ten Guilt lamps",
    mat="enamel", col=(0.020, 0.034, 0.026), hammer=True, under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14),
    ink=(0.62, 0.47, 0.22), wear=0.8, title="BINDING", sub="COMPRESSOR", maker="ORDO PONDERIS · MMXXVI", sigil=("scales", 300, 300, 40),
    labels=[("GUILT", 300, 368, 15)],
    recess=[("disc", 300, 640, 182, 1.2)],
    controls=[
        dict(k="vu", x=300, y=640, r=215, face=172, pivot=(300, 770), nl=214, v=0.42, face_col="bone", scale="gr"),
        *[dict(k="lamp", x=pt(300, 640, 252, a)[0], y=pt(300, 640, 252, a)[1], r=11, col=(1.0, 0.16, 0.05), lit=0.0 if i > 3 else 1.0 - 0.18 * i, style="dome")
          for i, a in enumerate([-64 + 128 * j / 9 for j in range(10)])],
        dict(k="step", x=150, y=1010, r=40, style="chicken_bone", pos=["OPTO", "VCA", "FET", "GLUE"], span=120, v=0, label="CHARACTER", lr=40),
        dict(k="knob", x=430, y=1010, r=62, style="iron_knurl", v=0.55, label="THRESHOLD", nums=["-40", "", "-20", "", "0"], numr=38, nt=21, major=(0, 5, 10, 15, 20), tl=8),
        dict(k="knob", x=120, y=1250, r=31, style="bakelite", v=0.3, label="ATTACK"),
        dict(k="knob", x=300, y=1250, r=31, style="bakelite", v=0.6, label="RELEASE"),
        dict(k="knob", x=480, y=1250, r=31, style="bakelite_red", v=0.2, label="TREMBLE"),
        dict(k="vslider", x=130, y0=1430, y1=1760, cw=56, ch=76, style="iron_fader", v=0.35, label="RATIO", ly=1810),
        dict(k="vslider", x=260, y0=1430, y1=1760, cw=56, ch=76, style="iron_fader", v=0.6, label="MAKEUP", ly=1810),
        dict(k="button", x=450, y=1450, r=30, style="bone_key", lit=1.0, label="AUTO", ldy=50),
        dict(k="button", x=450, y=1600, r=30, style="bone_key", lit=0.0, label="SC HP", ldy=50),
        dict(k="toggle", x=450, y=1770, v=1, label="", up="IN", dn="OUT"),
    ]))

APSE = finish(dict(
    name="APSE", concept="The Candle Vigil", focal="one oversized decay dial under seven vigil candles that burn with the tail",
    mat="bone", col=(0.50, 0.47, 0.41), under=(0.20, 0.18, 0.16), inlaycol=(0.22, 0.21, 0.19), ink=(0.05, 0.045, 0.04), wear=0.5,
    tarncol=(0.18, 0.15, 0.11), grime=1.3, title="APSE", sub="REVERB", maker="CAPELLA NOCTIS · MMXXVI", sigil=("moon", 300, 300, 34),
    recess=[("arch", 70 + 65 * i, 70 + 65 * i + 50, 410, 560, 25, 1.4) for i in range(7)],
    controls=[
        dict(k="candles", xs=[95 + 65 * i for i in range(7)], ytop=[452, 440, 428, 420, 428, 440, 452], ybase=548, w=26, lit=[1, 1, 1, 1, 0.75, 0.5, 0.0]),
        dict(k="knob", x=300, y=800, r=130, style="porcelain", v=0.48, label="DECAY", ldy=96, lsize=24, ticks=True, nt=31, major=(0, 5, 10, 15, 20, 25, 30), gap=14, tl=10,
             nums=["0.2", "0.5", "1", "2", "4", "7", "10"], numr=56, nsize=20),
        dict(k="step", x=300, y=1175, r=40, style="chicken_iron", pos=["CHAMBER", "HALL", "CATHEDRAL", "PLATE", "CRYPT", "FOREST"], span=200, v=2, label="ROOM", lr=52, lralt=76, psize=13, ldy=50),
        dict(k="knob", x=110, y=1395, r=31, style="pewter", v=0.5, label="SIZE"),
        dict(k="knob", x=300, y=1395, r=31, style="pewter", v=0.3, label="PRE"),
        dict(k="knob", x=490, y=1395, r=31, style="pewter", v=0.65, label="MIX"),
        dict(k="button", x=130, y=1580, r=28, style="pewter_key", lit=0.0, label="DUCK", ldy=48),
        dict(k="knob", x=300, y=1580, r=40, style="bone", v=0.25, label="SEANCE"),
        dict(k="button", x=470, y=1580, r=28, style="pewter_key", lit=1.0, label="FREEZE", ldy=48, lamp=(0.6, 0.75, 1.0)),
        dict(k="toggle", x=300, y=1780, v=1, up="IN", dn="OUT"),
    ]))

LIT_X = [108, 236, 364, 492]
LITANY = finish(dict(
    name="LITANY", concept="The Tablets of the Litany", focal="four bone tablets that rise and fall under an all-seeing eye",
    mat="lacquer", col=(0.075, 0.011, 0.009), under=(0.06, 0.05, 0.045), inlaycol=(0.58, 0.40, 0.14), ink=(0.60, 0.44, 0.20), wear=0.75,
    title="LITANY", sub="EQUALISER", maker="SCHOLA OCULI · MMXXVI", sigil=("mandorla", 300, 330, 58),
    labels=[("FREQUENCY", 300, 462, 15), ("+12", 52, 640, 14), ("0", 52, 985, 14), ("-12", 52, 1330, 14),
            ("BELL", 92, 1500, 14), ("SHELF", 188, 1500, 14)],
    inlay_lines=[([(80, 985), (520, 985)], 2.0)],
    controls=[
        *[dict(k="knob", x=x, y=520, r=28, style="brass_flute", v=v, ticks=True, nt=9, major=(0, 4, 8), gap=6, tl=7) for x, v in zip(LIT_X, (0.7, 0.55, 0.35, 0.2))],
        *[dict(k="vslider", x=x, y0=640, y1=1330, cw=70, ch=104, style="bone_tablet", v=v, label=n, ly=1392, slot=22, nt=13) for x, v, n in
          zip(LIT_X, (0.62, 0.45, 0.56, 0.7), ("HIGH", "PRES.", "BODY", "LOW"))],
        dict(k="step", x=140, y=1560, r=34, style="chicken_brass", pos=["", ""], span=70, v=0, label="SHAPE", lr=30),
        dict(k="lamp", x=300, y=1545, r=13, col=(1.0, 0.55, 0.12), lit=0.8, style="dome", label="SWING", ldy=42),
        dict(k="knob", x=460, y=1560, r=40, style="bone", v=0.35, label="SWING"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT"),
    ]))
LITANY["labels"] = [l for l in LITANY["labels"] if not (l[0] == "SWING" and l[1] == 300)]

SCROLL = finish(dict(
    name="SCROLL", concept="The Reliquary Reel", focal="two turning reels behind glass in a pointed brass reliquary",
    mat="wood", col=(0.12, 0.065, 0.035), under=(0.08, 0.05, 0.03), inlaycol=(0.56, 0.39, 0.14), ink=(0.50, 0.34, 0.13), wear=0.6,
    title="", maker="SCRIPTORIUM · MMXXVI", trim1=1110, sigil=None,
    labels=[("TAPE", 300, 1072, 17)],
    recess=[("rect", 114, 420, 486, 896, 4, 3.0)],
    controls=[
        dict(k="reliquary", x0=80, x1=520, ys=420, r=264, ybot=930, fw=34, wx0=114, wx1=486, wbot=896, reels=[(205, 600, 80), (395, 600, 80)], head=(300, 830),
             tymp=("ouroboros", 300, 330, 40), jewel=(300, 105, 14), banner=(960, 1040, "SCROLL")),
        dict(k="step", x=110, y=1230, r=34, style="chicken_brass", pos=["7.5", "15", "30"], span=90, v=1, label="SPEED", lr=32),
        dict(k="knob", x=300, y=1220, r=62, style="walnut_brass", v=0.45, label="DRIVE"),
        dict(k="knob", x=490, y=1230, r=31, style="brass_flute", v=0.2, label="HISS"),
        *[dict(k="hslider", y=y, x0=190, x1=505, cw=40, ch=56, style="brass_guide", v=v, label=n, lx=100) for y, v, n in
          zip((1410, 1500, 1590, 1680), (0.35, 0.2, 0.55, 0.4), ("WOW", "FLUTTER", "BUMP", "AGE"))],
        dict(k="toggle", x=300, y=1800, v=1, up="IN", dn="OUT"),
    ]))

BRAND = finish(dict(
    name="BRAND", concept="The Branding Iron", focal="one great drive knob under a riveted iron hood with two ember lamps",
    mat="blackiron", col=(0.030, 0.027, 0.025), under=(0.05, 0.045, 0.04), inlaycol=(0.52, 0.27, 0.12), ink=(0.78, 0.40, 0.15), wear=0.9,
    tarncol=(0.10, 0.04, 0.015), title="BRAND", sub="SATURATOR", maker="FERRUM SACRUM · MMXXVI", sigil=("irons", 300, 310, 40),
    labels=[("HEAT", 128, 834, 15), ("FED", 472, 834, 15)],
    controls=[
        dict(k="hood", x=300, y=680, r0=127, r1=175, a0=-110, a1=110, h=4.0, rivets=22),
        dict(k="knob", x=300, y=680, r=105, style="iron_big", v=0.62, label="DRIVE", ldy=118, lsize=24, ticks=False),
        dict(k="lamp", x=128, y=790, r=14, col=(1.0, 0.35, 0.05), lit=1.0, style="ember"),
        dict(k="lamp", x=472, y=790, r=14, col=(1.0, 0.35, 0.05), lit=0.35, style="ember"),
        dict(k="step", x=150, y=1120, r=46, style="chicken_iron", pos=["TAPE", "TUBE", "IRON", "DIODE", "FOLD", "RUST"], span=150, v=2, label="TYPE", lr=44, psize=13),
        dict(k="step", x=450, y=1120, r=46, style="chicken_copper", pos=["DARK", "", "", "", "", "", "", "", "", "", "BRIGHT"], span=230, v=6, label="TONE", lr=46, psize=12),
        dict(k="knob", x=150, y=1420, r=40, style="copper", v=0.7, label="MIX"),
        dict(k="knob", x=450, y=1420, r=40, style="copper", v=0.3, label="HUNGER"),
        dict(k="button", x=150, y=1720, r=32, style="iron_key", lit=1.0, label="AUTO GAIN", ldy=52, lamp=(1.0, 0.4, 0.08)),
        dict(k="toggle", x=450, y=1720, v=1, up="IN", dn="OUT"),
    ]))
BRAND["engrave_lines"] += knob_ticks(300, 680, 175, 11, -110, 110, l=12, gap=-30, w=0)  # placeholder (hood carries its own scale)
BRAND["engrave_lines"] = [e for e in BRAND["engrave_lines"] if e[1] > 0]
for i in range(11):
    a = 180 - 120 + 240 * i / 10 if False else None
# heat scale numerals round the lower arc of the hood
for i, n in enumerate(["0", "2", "4", "6", "8", "10"]):
    a = 180 + 70 - 140 * i / 5
    BRAND["labels"].append((n, *pt(300, 680, 150, a), 15))
    BRAND["engrave_lines"].append(([pt(300, 680, 122, a), pt(300, 680, 132, a)], 2.4))

SEAL = finish(dict(
    name="SEAL", concept="The Bound Seal", focal="a heavy iron bar meter chained at the crown and strapped at the foot",
    mat="brass", col=(0.27, 0.185, 0.075), under=(0.3, 0.2, 0.08), inlaycol=(0.12, 0.08, 0.04), ink=(0.03, 0.02, 0.01), wear=0.7, tarnish=0.5, grime=0.7,
    tarncol=(0.06, 0.05, 0.025), title="SEAL", sub="LIMITER", ty=150, maker="SIGILLUM · MMXXVI", sigil=("padlock", 385, 400, 40), sigilkind="engrave",
    trim1=232, labels=[*[(n, 214, 1540 - 60 * i, 14) for n, i in (("0", 0), ("3", 4), ("6", 8), ("10", 12), ("20", 19))], ("GR", 120, 1612, 15)],
    recess=[("rect", 62, 320, 178, 1584, 10, 1.6)],
    controls=[
        dict(k="chain", y=270, x0=58, x1=542, link=36),
        dict(k="barmeter", x0=62, x1=178, y0=320, y1=1584, n=20, seg=(68, 44), y_first=1540, pitch=60, lit=9),
        dict(k="knob", x=385, y=640, r=70, style="seal_wax", v=0.4, label="GAIN", ldy=50),
        dict(k="knob", x=385, y=930, r=46, style="iron_knurl", v=0.85, label="CEILING"),
        dict(k="knob", x=385, y=1170, r=40, style="bakelite", v=0.4, label="RELEASE"),
        dict(k="knob", x=385, y=1390, r=34, style="bone", v=0.25, label="WAX"),
        dict(k="strap", y0=1640, y1=1712, buckle=420),
        dict(k="toggle", x=300, y=1800, v=1, up="IN", dn="OUT"),
    ]))

SIX = [BINDING, APSE, LITANY, SCROLL, BRAND, SEAL]
