"""Wide, bold plates, batch C: STRIKE, CHOIR, ECHOES, GILDING, SHACKLE (slots 11 to 15). See wide.py."""
from wide import bold, kn, lamp, pt, CX, MIN, LAB, BIG

# the anvil and its hammer, 1.3x, moved as one piece (anim and glow boxes with it)
def _st(x, y): return (CX + 1.3 * (x - 290), 400 + 1.3 * (y - 440))
def _stbox(x0, y0, x1, y1): return (*_st(x0, y0), *_st(x1, y1))

STRIKE = bold(dict(
    name="STRIKE", tag="st", mid=11, concept="The Anvil", focal="an iron anvil with a hammer that falls on every transient, throwing sparks",
    mat="iron", col=(0.034, 0.032, 0.031), under=(0.05, 0.04, 0.03), inlaycol=(0.56, 0.39, 0.14), ink=(0.66, 0.50, 0.30), wear=0.9,
    tarncol=(0.12, 0.05, 0.02), title="STRIKE", sub="TRANSIENTS", maker="FABRI MALLEI · MMXXVI", sigil=("anvil", CX, 316, 36),
    controls=[
        dict(k="anvil", x=_st(270, 620)[0], y=_st(270, 620)[1], s=1.3, pivot=_st(500, 780), haft=262 * 1.3, a0=-14, lit=0.8,
             anim=dict(mode="rot", a0=-14, a1=-37, n=24, box=_stbox(240, 380, 560, 830), src=("mod", 0, 0, 1, 0))),
        dict(k="glow", box=_stbox(70, 440, 270, 600), feather=14, src=("mod", 0, 0, 1, 0), flicker=True, id="sparks"),
        kn(200, 1170, 90, "iron_knurl", 0.5, "ATTACK", nums=["-", "", "0", "", "+"], numr=56, nsize=44, pid="st_attack"),
        kn(700, 1170, 90, "iron_knurl", 0.5, "SUSTAIN", nums=["-", "", "0", "", "+"], numr=56, nsize=44, pid="st_sustain"),
        kn(CX, 1380, 64, "bakelite", 0.3, "SPEED", pid="st_speed"),
        kn(175, 1560, 58, "copper", 0.0, "ANVIL", pid="st_anvil"),
        kn(725, 1560, 58, "copper", 0.4, "TUNE", pid="st_tune"),
        dict(k="toggle", x=CX, y=1770, v=1, up="IN", dn="OUT", pid="st_in"),
    ]))

# four lancets, wider apart and 1.25x
CH_X = [180, 360, 540, 720]
CH_W, CH_YS, CH_YB = 124, 546, 1016
CHOIR = bold(dict(
    name="CHOIR", tag="ch", mid=12, concept="The Four Lights", focal="four lancet windows of stained glass, one lit for each voice that sings",
    mat="lacquer", col=(0.010, 0.016, 0.042), under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.50, 0.30), wear=0.7,
    title="CHOIR", sub="CHORUS", maker="SCHOLA CANTORUM · MMXXVI", sigil=("lyre", CX, 316, 36),
    recess=[("arch", x - CH_W / 2, x + CH_W / 2, CH_YS, CH_YB, CH_W * 1.45, 1.0) for x in CH_X],
    controls=[
        dict(k="lancets", xs=CH_X, w=CH_W, ys=CH_YS, ybot=CH_YB, pointed=1.45, framemat="pewter", lit=0.7),
        *[dict(k="glow", box=(x - 84, 382, x + 84, 1040), feather=12, src=("mod", i, 0, 1, 0), id=f"voice{i}") for i, x in enumerate(CH_X)],
        dict(k="step", x=200, y=1210, r=64, style="chicken_bone", pos=["I", "II", "III", "IV"], span=110, v=1, label="VOICES", lr=56, ldy=82, pid="ch_voices"),
        kn(CX, 1210, 90, "pewter", 0.3, "RATE", nums=["", "", "", "", ""], pid="ch_rate"),
        kn(165, 1510, 50, "bakelite", 0.4, "DEPTH", pid="ch_depth"),
        kn(CX, 1510, 50, "bakelite", 0.7, "WIDTH", pid="ch_width"),
        kn(735, 1510, 50, "bakelite_red", 0.3, "AGE", pid="ch_age"),
        kn(725, 1210, 64, "bone", 0.5, "MIX", pid="ch_mix"),
        dict(k="toggle", x=CX, y=1775, v=1, up="IN", dn="OUT", pid="ch_in"),
    ]))

# the crypt, 1.12x; its five lamps move and grow with it
EC_W, EC_YS, EC_YB = 403, 752, 1010
def _echo_lamps():
    return [lamp(CX, EC_YB - 31 - 31.4 * k, ("mod", 0, 0.15 * k, 0.15 * k + 0.25, 0), col=(1.0, 0.55, 0.15), r=(11 - k * 1.3) * 1.15) for k in range(5)]
ECHOES = bold(dict(
    name="ECHOES", tag="ec", mid=13, concept="The Crypt", focal="five arches receding into the dark, a lamp lit in each as the repeats sound",
    mat="iron", col=(0.055, 0.053, 0.050), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.55, 0.45), wear=0.7,
    tarncol=(0.04, 0.04, 0.035), title="ECHOES", sub="DELAY", maker="OSSARIUM · MMXXVI", sigil=("arches", CX, 316, 34),
    recess=[("arch", CX - EC_W / 2, CX + EC_W / 2, EC_YS, EC_YB, EC_W, 1.2)],
    controls=[
        dict(k="crypt", x=CX, ys=EC_YS, ybot=EC_YB, w=EC_W, n=5, pointed=1.0, mat="pewter"),
        *_echo_lamps(),
        kn(CX, 1180, 94, "iron_knurl", 0.4, "TIME", nums=["20", "", "", "", "2s"], numr=56, pid="ec_time"),
        kn(190, 1320, 58, "pewter", 0.35, "FEEDBACK", pid="ec_fb"),
        kn(710, 1320, 58, "pewter", 0.25, "MIX", pid="ec_mix"),
        kn(175, 1570, 50, "bakelite", 0.4, "TONE", pid="ec_tone"),
        kn(CX, 1570, 50, "bakelite", 0.3, "WEAR", pid="ec_wear"),
        kn(725, 1570, 50, "bakelite_red", 0.0, "SCATTER", pid="ec_scatter"),
        dict(k="toggle", x=310, y=1790, v=0, up="PING", dn="OFF", id="PING", pid="ec_ping"),
        dict(k="toggle", x=590, y=1790, v=1, up="IN", dn="OUT", pid="ec_in"),
    ]))

# two cartouches across the wide plate, the switches 1.4x with their words spread
GILDING = bold(dict(
    name="GILDING", tag="gd", mid=14, concept="The Gilded Pair", focal="two great stepped switches, each framed in a raised cartouche of gold leaf",
    mat="lacquer", col=(0.012, 0.011, 0.010), under=(0.06, 0.05, 0.04), inlaycol=(0.62, 0.45, 0.17), ink=(0.62, 0.46, 0.20), wear=0.6,
    title="GILDING", sub="PASSIVE EQ", maker="AURIFICES · MMXXVI", sigil=("sunleaf", CX, 316, 36),
    labels=[("LOW", CX, 385, LAB), ("HIGH", CX, 1110, LAB), ("HEAT", CX, 985, MIN)],
    controls=[
        dict(k="cartouche", x=CX, y=610, w=720, h=380),
        dict(k="step", x=CX, y=650, r=84, style="chicken_iron", pos=["20", "30", "60", "100"], span=200, v=1, label="", lr=92, id="LOW FREQ", pid="gd_lfreq"),   # lower and wider: 30 and 60 ran under the frame
        kn(175, 920, 64, "brass_flute", 0.3, "BOOST", id="LOW BOOST", pid="gd_lboost"),
        lamp(CX, 925, ("mod", 0, 0, 0.3, 0), col=(1.0, 0.35, 0.05), r=19, style="ember"),
        kn(725, 920, 64, "brass_flute", 0.1, "ATTEN", id="LOW ATTEN", pid="gd_latten"),
        dict(k="cartouche", x=CX, y=1330, w=720, h=380),
        dict(k="step", x=CX, y=1395, r=84, style="chicken_iron", pos=["3k", "4k", "5k", "8k", "10k", "12k", "16k"], span=220, v=3, label="", lr=92,   # lower: 8k ran under the frame
             id="HIGH FREQ", pid="gd_hfreq"),
        kn(175, 1640, 64, "brass_flute", 0.2, "BOOST", id="HIGH BOOST", pid="gd_hboost"),
        kn(725, 1640, 64, "brass_flute", 0.0, "ATTEN", id="HIGH ATTEN", pid="gd_hatten"),
        dict(k="toggle", x=CX, y=1700, v=1, up="IN", dn="OUT", pid="gd_in"),
    ]))

# the shackle ring 1.3x, its dial numerals at the floor
SHACKLE = bold(dict(
    name="SHACKLE", tag="sh", mid=15, concept="The Open Shackle", focal="a forged iron ring with its pin drawn, a needle sweeping two thirds of the way round it",
    mat="enamel", col=(0.045, 0.017, 0.011), hammer=True, under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.52, 0.38), wear=0.85,
    title="SHACKLE", sub="COMPRESSOR", maker="CATENARII · MMXXVI", sigil=("shackle", CX, 316, 36),
    recess=[("disc", CX, 690, 214, 1.2)],
    controls=[
        dict(k="meter", id="ring", style="shackle", x=CX, y=690, r=266, face=208, pivot=(CX, 690), nl=182, a0=-120, a1=120, v=0.3,
             dial=dict(base=(0.05, 0.045, 0.04), ink=(0.66, 0.58, 0.42), redc=(0.45, 0.05, 0.02), lo=0, hi=20, curve=1, rs=150, numr=32, numsize=30,
                       marks=[(0, "0"), (1, "1"), (3, "3"), (5, "5"), (10, "10"), (20, "20")], minor=[0.5, 1.5, 2, 2.5, 4, 6, 7, 8, 9, 12, 15], red=10,
                       texts=[("GR", CX, 794, 30)], fox=0.1, seed=15),
             emit=0.5, ncol="bone", pcap=23, pcapmat="brass_dark", src=("mod", 0, 0, 20, 1), flicker=True),
        kn(235, 1160, 99, "iron_big", 0.3, "SQUEEZE", pid="sh_squeeze"),
        dict(k="vslider", x=690, y0=1065, y1=1240, cw=84, ch=100, slot=29, style="iron_fader", v=0.4, label="STRAIN", ly=1368, pid="sh_strain"),   # at its ends the cap reached the ring and covered STRAIN
        dict(k="step", x=CX, y=1500, r=64, style="chicken_iron", pos=["SLOW", "MED", "FAST"], span=120, v=1, label="SPEED", lr=66, ldy=100, pid="sh_speed"),
        kn(165, 1500, 54, "bakelite", 0.1, "RATTLE", pid="sh_rattle"),
        kn(735, 1500, 64, "pewter", 1.0, "MIX", pid="sh_mix"),
        dict(k="toggle", x=CX, y=1780, v=1, up="IN", dn="OUT", pid="sh_in"),
    ]))

CARDS = [STRIKE, CHOIR, ECHOES, GILDING, SHACKLE]
