"""The other fifteen faceplates, each its own object: one concept, one hero, a layout built round it.
Same family as specs6: the top-left light, engraving, screws, double border and the signature trim. Kit 2x px (600 x 2100).
Each spec also carries what the exporter needs: tag, mid (the card's id in Sanctum), pids, and per control src / anim."""
import math
from specs6 import finish, pt, knob_ticks

def lamp(x, y, src, col=(1.0, 0.42, 0.08), r=12, style="dome", **kw):
    return dict(k="lamp", x=x, y=y, r=r, col=col, lit=kw.pop("lit", 0.0), style=style, src=src, **kw)

# ---------- 1 VEIL: the shroud behind a slit window ----------
VEIL = finish(dict(
    name="VEIL", tag="vl", mid=1, concept="The Shroud Window", focal="a velvet shroud parted behind a slit window, a ghost light behind it",
    mat="lacquer", col=(0.024, 0.014, 0.026), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.58, 0.44, 0.22), wear=0.7,
    title="VEIL", sub="FILTER", maker="SODALITAS VELI · MMXXVI", sigil=("veil", 300, 300, 34),
    labels=[("HEAT", 300, 1418, 14)],
    recess=[("rect", 226, 396, 374, 964, 70, 5.0)],
    controls=[
        dict(k="shroud", x0=230, x1=370, ys=470, ybot=960, fw=30, lit=0.6, shutters=[(470, 512), (912, 956)]),
        dict(k="glow", box=(190, 380, 410, 1000), feather=10, src=("mod", 1, 0, 0.5, 0), flicker=True, id="ghost"),
        dict(k="knob", x=140, y=1120, r=52, style="iron_knurl", v=0.25, label="HIGH PASS", nums=["20", "", "", "", "1k"], numr=36, nsize=14, pid="vl_hp"),
        dict(k="step", x=300, y=1120, r=34, style="chicken_brass", pos=["12", "24", "48"], span=90, v=1, label="SLOPE", ldy=60, lr=32, pid="vl_slope"),
        dict(k="knob", x=460, y=1120, r=52, style="iron_knurl", v=0.7, label="LOW PASS", nums=["1k", "", "", "", "20k"], numr=36, nsize=14, pid="vl_lp"),
        dict(k="knob", x=140, y=1380, r=36, style="bakelite_red", v=0.2, label="DRIVE", pid="vl_drive"),
        lamp(300, 1370, ("mod", 0, 0, 0.3, 0), col=(1.0, 0.35, 0.05), r=13, style="ember"),
        dict(k="knob", x=460, y=1380, r=40, style="bone", v=0.15, label="HAUNT", pid="vl_haunt"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="vl_in"),
    ]))

# ---------- 3 HUSH: the confessional grille ----------
HUSH = finish(dict(
    name="HUSH", tag="hs", mid=3, concept="The Confessional Grille", focal="a pierced brass grille with a lamp behind it that brightens as the esses are cut",
    mat="wood", col=(0.055, 0.030, 0.017), under=(0.05, 0.032, 0.022), inlaycol=(0.56, 0.39, 0.14), ink=(0.52, 0.36, 0.14), wear=0.6,
    title="HUSH", sub="DE-ESSER", maker="SIGILLUM CONFESSIONIS · MMXXVI", sigil=("grille", 300, 300, 30),
    recess=[("disc", 300, 640, 176, 2.6)],
    controls=[
        dict(k="grille", x=300, y=640, r=205, rim=30, pitch=34, lit=0.7),
        dict(k="glow", box=(124, 464, 476, 816), feather=14, disc=True, src=("mod", 0, 0, 12, 0), id="grille"),
        dict(k="knob", x=300, y=1050, r=62, style="walnut_brass", v=0.42, label="FREQUENCY", ldy=62, nums=["3k", "", "6k", "", "12k"], numr=38, nsize=15,
             nt=21, major=(0, 5, 10, 15, 20), tl=8, pid="hs_freq"),
        dict(k="knob", x=130, y=1310, r=40, style="pewter", v=0.45, label="AMOUNT", pid="hs_amt"),
        dict(k="knob", x=470, y=1310, r=40, style="bone", v=0.1, label="MERCY", pid="hs_mercy"),
        dict(k="button", x=170, y=1540, r=30, style="bone_key", lit=1.0, label="AUTO", ldy=50, pid="hs_auto"),
        dict(k="button", x=430, y=1540, r=30, style="pewter_key", lit=0.0, label="LISTEN", ldy=50, lamp=(0.6, 0.75, 1.0), pid="hs_listen"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="hs_in"),
    ]))

# ---------- 6 UNDERTOW: the drowned bell's porthole ----------
UNDERTOW = finish(dict(
    name="UNDERTOW", tag="un", mid=6, concept="The Drowned Bell", focal="a bolted porthole with a needle swinging over black-green water",
    mat="iron", col=(0.032, 0.048, 0.046), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.56, 0.50, 0.38), wear=0.8,
    tarncol=(0.05, 0.09, 0.07), title="UNDERTOW", tsize=52, sub="LOW END", maker="CAMPANA SUBMERSA · MMXXVI", sigil=("bell", 300, 300, 32),
    labels=[("SUB", 300, 940, 14)],
    recess=[("disc", 300, 650, 172, 1.2)],
    controls=[
        dict(k="meter", id="sea", style="porthole", x=300, y=650, r=218, face=166, bolts=8, pivot=(300, 745), nl=196, a0=-50, a1=50, v=0.5,
             dial=dict(base=(0.045, 0.085, 0.075), ink=(0.66, 0.60, 0.44), redc=(0.45, 0.06, 0.03), lo=-12, hi=12, curve=0, rs=162,
                       marks=[(-12, "-12"), (-6, "-6"), (0, "0"), (6, "+6"), (12, "+12")], minor=list(range(-12, 13)), red=6,
                       texts=[("dB", 300, 640, 16), ("CAMPANA", 300, 792, 13)], fox=0.15, seed=12),
             emit=0.6, ncol="bone", pcapmat="brass_dark", src=("mod", 0, -12, 12, 0), flicker=True),
        lamp(300, 900, ("mod", 1, 0, 1, 0), col=(0.15, 0.8, 0.65), r=14),
        dict(k="knob", x=300, y=1130, r=70, style="iron_big", v=0.4, label="WEIGHT", nums=["-", "", "0", "", "+"], numr=40, pid="un_weight"),
        dict(k="knob", x=120, y=1410, r=36, style="copper", v=0.3, label="TUNE", pid="un_tune"),
        dict(k="knob", x=300, y=1410, r=36, style="pewter", v=0.2, label="ROOM", pid="un_room"),
        dict(k="knob", x=480, y=1410, r=36, style="bakelite", v=0.1, label="PULL", pid="un_pull"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="un_in"),
    ]))

# ---------- 8 MEASURE: the measuring rod ----------
MEASURE = finish(dict(
    name="MEASURE", tag="ms", mid=8, concept="The Measuring Rod", focal="a long bone rule across the plate with a brass rider that walks to the loudness",
    mat="enamel", col=(0.030, 0.034, 0.046), hammer=True, under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.46, 0.22), wear=0.8,
    title="MEASURE", tsize=56, sub="LOUDNESS", maker="REGULA SANCTA · MMXXVI", sigil=("rod", 300, 300, 32),
    labels=[("TARGET  LUFS", 300, 580, 13), ("GR", 300, 690, 14), ("TRUE PEAK", 450, 1532, 17)],
    controls=[
        dict(k="rod", x0=70, x1=530, y=480, h=92, lo=-30, hi=0, m0=98, m1=502, targets=[-23, -18, -16, -14], red=-9, cw=46, v=0.0,
             anim=dict(mode="move", dx=404, dy=0, n=64, box=(56, 404, 544, 548), src=("lufs", 0, -30, 0, 0))),
        lamp(300, 650, ("mod", 0, 0, 3, 0), r=12),
        dict(k="step", x=150, y=910, r=46, style="chicken_brass", pos=["-14", "-16", "-18", "-23"], span=120, v=2, label="TARGET", ldy=60, lr=40, pid="lm_target"),
        dict(k="knob", x=430, y=910, r=62, style="brass_flute", v=0.45, label="GAIN", nums=["-12", "", "", "", "+24"], numr=38, nsize=14, pid="lm_gain"),
        dict(k="knob", x=110, y=1190, r=34, style="iron_knurl", v=0.9, label="CEILING", pid="lm_ceil"),
        dict(k="knob", x=300, y=1190, r=34, style="bakelite", v=0.3, label="RELEASE", pid="lm_rel"),
        dict(k="knob", x=490, y=1190, r=34, style="pewter", v=0.3, label="LOOK", pid="lm_look"),
        dict(k="knob", x=150, y=1450, r=40, style="bakelite_red", v=0.0, label="IRON", pid="lm_iron"),
        dict(k="toggle", x=450, y=1440, v=1, up="TP", dn="OFF", id="TP", pid="lm_tp"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="lm_in"),
    ]))

# ---------- 9 VIGIL: the lantern ----------
VIGIL = finish(dict(
    name="VIGIL", tag="vg", mid=9, concept="The Vigil Lantern", focal="a pierced iron lantern on a chain whose candle burns while the gate is open",
    mat="blackiron", col=(0.028, 0.026, 0.025), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.70, 0.52, 0.25), wear=0.9,
    tarncol=(0.08, 0.04, 0.015), title="VIGIL", sub="GATE", maker="CUSTODES NOCTIS · MMXXVI", sigil=("lantern", 300, 300, 30),
    controls=[
        dict(k="lantern", x=300, y=520, w=200, h=310, cap=90, hook=362, cw=22, ch=130, lit=0.8),
        dict(k="glow", box=(180, 410, 420, 910), feather=14, src=("mod", 0, 0, 1, 0), flicker=True, id="lantern"),
        dict(k="knob", x=300, y=1090, r=66, style="iron_big", v=0.4, label="THRESHOLD", nums=["-80", "", "-40", "", "0"], numr=40, pid="vg_thr"),
        dict(k="knob", x=120, y=1350, r=34, style="pewter", v=0.5, label="RANGE", pid="vg_range"),
        dict(k="knob", x=300, y=1350, r=34, style="pewter", v=0.35, label="RELEASE", pid="vg_rel"),
        dict(k="knob", x=480, y=1350, r=34, style="bone", v=0.0, label="DARKEN", pid="vg_darken"),
        dict(k="knob", x=300, y=1585, r=40, style="copper", v=0.25, label="KEY", pid="vg_key"),
        dict(k="toggle", x=300, y=1800, v=1, up="IN", dn="OUT", pid="vg_in"),
    ]))

# ---------- 11 STRIKE: the anvil and the hammer ----------
STRIKE = finish(dict(
    name="STRIKE", tag="st", mid=11, concept="The Anvil", focal="an iron anvil with a hammer that falls on every transient, throwing sparks",
    mat="iron", col=(0.034, 0.032, 0.031), under=(0.05, 0.04, 0.03), inlaycol=(0.56, 0.39, 0.14), ink=(0.66, 0.50, 0.30), wear=0.9,
    tarncol=(0.12, 0.05, 0.02), title="STRIKE", sub="TRANSIENTS", maker="FABRI MALLEI · MMXXVI", sigil=("anvil", 300, 300, 32),
    controls=[
        dict(k="anvil", x=270, y=620, s=1.0, pivot=(500, 780), haft=262, a0=-14, lit=0.8,
             anim=dict(mode="rot", a0=-14, a1=-37, n=24, box=(240, 380, 560, 830), src=("mod", 0, 0, 1, 0))),
        dict(k="glow", box=(70, 440, 270, 600), feather=12, src=("mod", 0, 0, 1, 0), flicker=True, id="sparks"),
        dict(k="knob", x=150, y=1090, r=56, style="iron_knurl", v=0.5, label="ATTACK", nums=["-", "", "0", "", "+"], numr=36, pid="st_attack"),
        dict(k="knob", x=450, y=1090, r=56, style="iron_knurl", v=0.5, label="SUSTAIN", nums=["-", "", "0", "", "+"], numr=36, pid="st_sustain"),
        dict(k="knob", x=300, y=1320, r=40, style="bakelite", v=0.3, label="SPEED", pid="st_speed"),
        dict(k="knob", x=120, y=1360, r=36, style="copper", v=0.0, label="ANVIL", pid="st_anvil"),
        dict(k="knob", x=480, y=1360, r=36, style="copper", v=0.4, label="TUNE", pid="st_tune"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="st_in"),
    ]))

# ---------- 12 CHOIR: four lancet windows ----------
CH_X = [105, 235, 365, 495]
CHOIR = finish(dict(
    name="CHOIR", tag="ch", mid=12, concept="The Four Lights", focal="four lancet windows of stained glass, one lit for each voice that sings",
    mat="lacquer", col=(0.010, 0.016, 0.042), under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.50, 0.30), wear=0.7,
    title="CHOIR", sub="CHORUS", maker="SCHOLA CANTORUM · MMXXVI", sigil=("lyre", 300, 300, 32),
    recess=[("arch", x - 48, x + 48, 520, 900, 96 * 1.45, 1.0) for x in CH_X],
    controls=[
        dict(k="lancets", xs=CH_X, w=96, ys=520, ybot=900, pointed=1.45, framemat="pewter", lit=0.7),
        *[dict(k="glow", box=(x - 64, 392, x + 64, 920), feather=10, src=("mod", i, 0, 1, 0), id=f"voice{i}") for i, x in enumerate(CH_X)],
        dict(k="step", x=150, y=1110, r=40, style="chicken_bone", pos=["I", "II", "III", "IV"], span=120, v=1, label="VOICES", ldy=60, lr=38, pid="ch_voices"),
        dict(k="knob", x=440, y=1110, r=56, style="pewter", v=0.3, label="RATE", nums=["", "", "", "", ""], pid="ch_rate"),
        dict(k="knob", x=110, y=1360, r=32, style="bakelite", v=0.4, label="DEPTH", pid="ch_depth"),
        dict(k="knob", x=300, y=1360, r=32, style="bakelite", v=0.7, label="WIDTH", pid="ch_width"),
        dict(k="knob", x=490, y=1360, r=32, style="bakelite_red", v=0.3, label="AGE", pid="ch_age"),
        dict(k="knob", x=300, y=1580, r=40, style="bone", v=0.5, label="MIX", pid="ch_mix"),
        dict(k="toggle", x=300, y=1800, v=1, up="IN", dn="OUT", pid="ch_in"),
    ]))

# ---------- 13 ECHOES: arches receding into the crypt ----------
def _echo_lamps():
    # five lamps down the floor of the crypt, smaller as they recede; each lights in turn with the repeats
    return [lamp(300, 902 - 28 * k, ("mod", 0, 0.15 * k, 0.15 * k + 0.25, 0), col=(1.0, 0.55, 0.15), r=11 - k * 1.3) for k in range(5)]
ECHOES = finish(dict(
    name="ECHOES", tag="ec", mid=13, concept="The Crypt", focal="five arches receding into the dark, a lamp lit in each as the repeats sound",
    mat="iron", col=(0.055, 0.053, 0.050), under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.55, 0.45), wear=0.7,
    tarncol=(0.04, 0.04, 0.035), title="ECHOES", sub="DELAY", maker="OSSARIUM · MMXXVI", sigil=("arches", 300, 300, 30),
    recess=[("arch", 120, 480, 700, 930, 360, 1.2)],
    controls=[
        dict(k="crypt", x=300, ys=700, ybot=930, w=360, n=5, pointed=1.0, mat="pewter"),
        *_echo_lamps(),
        dict(k="knob", x=300, y=1090, r=66, style="iron_knurl", v=0.4, label="TIME", nums=["20", "", "", "", "2s"], numr=40, nsize=15, pid="ec_time"),
        dict(k="knob", x=130, y=1340, r=40, style="pewter", v=0.35, label="FEEDBACK", pid="ec_fb"),
        dict(k="knob", x=470, y=1340, r=40, style="pewter", v=0.25, label="MIX", pid="ec_mix"),
        dict(k="knob", x=110, y=1570, r=32, style="bakelite", v=0.4, label="TONE", pid="ec_tone"),
        dict(k="knob", x=300, y=1570, r=32, style="bakelite", v=0.3, label="WEAR", pid="ec_wear"),
        dict(k="knob", x=490, y=1570, r=32, style="bakelite_red", v=0.0, label="SCATTER", pid="ec_scatter"),
        dict(k="toggle", x=160, y=1800, v=0, up="PING", dn="OFF", id="PING", pid="ec_ping"),
        dict(k="toggle", x=440, y=1800, v=1, up="IN", dn="OUT", pid="ec_in"),
    ]))

# ---------- 14 GILDING: two great switches on gold leaf ----------
GILDING = finish(dict(
    name="GILDING", tag="gd", mid=14, concept="The Gilded Pair", focal="two great stepped switches, each framed in a raised cartouche of gold leaf",
    mat="lacquer", col=(0.012, 0.011, 0.010), under=(0.06, 0.05, 0.04), inlaycol=(0.62, 0.45, 0.17), ink=(0.62, 0.46, 0.20), wear=0.6,
    title="GILDING", tsize=56, sub="PASSIVE EQ", maker="AURIFICES · MMXXVI", sigil=("sunleaf", 300, 300, 32),
    labels=[("LOW", 300, 410, 15), ("HIGH", 300, 980, 15), ("HEAT", 300, 880, 14)],
    controls=[
        dict(k="cartouche", x=300, y=580, w=480, h=300),
        dict(k="step", x=300, y=580, r=62, style="chicken_iron", pos=["20", "30", "60", "100"], span=120, v=1, label="", lr=34, id="LOW FREQ", pid="gd_lfreq"),
        dict(k="knob", x=120, y=830, r=40, style="brass_flute", v=0.3, label="BOOST", id="LOW BOOST", pid="gd_lboost"),
        lamp(300, 835, ("mod", 0, 0, 0.3, 0), col=(1.0, 0.35, 0.05), r=12, style="ember"),
        dict(k="knob", x=480, y=830, r=40, style="brass_flute", v=0.1, label="ATTEN", id="LOW ATTEN", pid="gd_latten"),
        dict(k="cartouche", x=300, y=1150, w=480, h=300),
        dict(k="step", x=300, y=1150, r=62, style="chicken_iron", pos=["3k", "4k", "5k", "8k", "10k", "12k", "16k"], span=200, v=3, label="", lr=34, psize=13, id="HIGH FREQ", pid="gd_hfreq"),
        dict(k="knob", x=120, y=1400, r=40, style="brass_flute", v=0.2, label="BOOST", id="HIGH BOOST", pid="gd_hboost"),
        dict(k="knob", x=480, y=1400, r=40, style="brass_flute", v=0.0, label="ATTEN", id="HIGH ATTEN", pid="gd_hatten"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="gd_in"),
    ]))

# ---------- 15 SHACKLE: the open shackle ring ----------
SHACKLE = finish(dict(
    name="SHACKLE", tag="sh", mid=15, concept="The Open Shackle", focal="a forged iron ring with its pin drawn, a needle sweeping two thirds of the way round it",
    mat="enamel", col=(0.045, 0.017, 0.011), hammer=True, under=(0.05, 0.045, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.52, 0.38), wear=0.85,
    title="SHACKLE", tsize=56, sub="COMPRESSOR", maker="CATENARII · MMXXVI", sigil=("shackle", 300, 300, 32),
    recess=[("disc", 300, 650, 166, 1.2)],
    controls=[
        dict(k="meter", id="ring", style="shackle", x=300, y=650, r=205, face=160, pivot=(300, 650), nl=140, a0=-120, a1=120, v=0.3,
             dial=dict(base=(0.05, 0.045, 0.04), ink=(0.66, 0.58, 0.42), redc=(0.45, 0.05, 0.02), lo=0, hi=20, curve=1, rs=118, numr=26,
                       marks=[(0, "0"), (1, "1"), (3, "3"), (5, "5"), (10, "10"), (20, "20")], minor=[0.5, 1.5, 2, 2.5, 4, 6, 7, 8, 9, 12, 15], red=10,
                       texts=[("GR", 300, 730, 18)], fox=0.1, seed=15),
             emit=0.5, ncol="bone", pcap=18, pcapmat="brass_dark", src=("mod", 0, 0, 20, 1), flicker=True),
        dict(k="knob", x=160, y=1060, r=62, style="iron_big", v=0.3, label="SQUEEZE", pid="sh_squeeze"),
        dict(k="vslider", x=450, y0=960, y1=1250, cw=56, ch=76, style="iron_fader", v=0.4, label="STRAIN", ly=1300, pid="sh_strain"),
        dict(k="step", x=160, y=1330, r=40, style="chicken_iron", pos=["SLOW", "MED", "FAST"], span=100, v=1, label="SPEED", ldy=60, lr=40, psize=13, pid="sh_speed"),
        dict(k="knob", x=160, y=1580, r=34, style="bakelite", v=0.1, label="RATTLE", pid="sh_rattle"),
        dict(k="knob", x=450, y=1510, r=40, style="pewter", v=1.0, label="MIX", pid="sh_mix"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="sh_in"),
    ]))

# ---------- 16 COVENANT: the parchment window and the wax drop ----------
COVENANT = finish(dict(
    name="COVENANT", tag="cv", mid=16, concept="The Sealed Covenant", focal="a parchment meter in a brass frame, a drop of red wax swelling under it",
    mat="lacquer", col=(0.034, 0.021, 0.013), under=(0.06, 0.05, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.62, 0.46, 0.22), wear=0.7,
    title="COVENANT", tsize=50, sub="BUS COMPRESSOR", maker="FOEDUS · MMXXVI", sigil=("covenant", 300, 300, 30),
    recess=[("rect", 92, 417, 508, 693, 4, 1.6)],
    controls=[
        dict(k="meter", id="parch", style="rect", shape="rect", rect=(95, 420, 505, 690), border=26, pivot=(300, 800), nl=322, a0=-40, a1=40, v=0.3,
             dial=dict(base=(0.66, 0.58, 0.42), ink=(0.10, 0.05, 0.02), lo=0, hi=20, curve=1, rs=300,
                       marks=[(0, "0"), (1, "1"), (2, "2"), (4, "4"), (8, "8"), (20, "20")], minor=[0.5, 1.5, 3, 5, 6, 10, 14], red=8,
                       texts=[("GR", 300, 610, 22), ("dB", 300, 640, 14)], seed=16),
             pcap=0, src=("mod", 0, 0, 20, 1), flicker=False),
        dict(k="waxdrop", x=300, y=736, r=30, v=0.5,
             anim=dict(mode="scale", s0=0.45, s1=1.15, n=24, box=(258, 722, 342, 840), src=("mod", 0, 0, 20, 1))),
        dict(k="knob", x=300, y=1010, r=60, style="walnut_brass", v=0.6, label="THRESHOLD", nums=["-40", "", "-20", "", "0"], numr=38, nsize=15, pid="cv_thr"),
        dict(k="step", x=110, y=1290, r=34, style="chicken_brass", pos=["1.5", "2", "4", "10"], span=110, v=1, label="RATIO", ldy=60, lr=34, psize=13, pid="cv_ratio"),
        dict(k="step", x=300, y=1290, r=34, style="chicken_brass", pos=[".1", ".3", "1", "3", "10", "30"], span=160, v=3, label="ATTACK", ldy=60, lr=34, psize=12, pid="cv_attack"),
        dict(k="step", x=490, y=1290, r=34, style="chicken_brass", pos=[".1", ".3", ".6", "1.2", "A"], span=140, v=4, label="RELEASE", ldy=60, lr=34, psize=12, pid="cv_release"),
        dict(k="knob", x=150, y=1550, r=40, style="pewter", v=1.0, label="MIX", pid="cv_mix"),
        dict(k="button", x=450, y=1550, r=30, style="bone_key", lit=0.0, label="OATH", ldy=50, lamp=(1.0, 0.12, 0.05), pid="cv_oath"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="cv_in"),
    ]))

# ---------- 18 SHEAR: the crossed blades ----------
SHEAR = finish(dict(
    name="SHEAR", tag="sr", mid=18, concept="The Shears", focal="two crossed steel blades pinned by a red jewel that cracks with light when the peaks are cut",
    mat="enamel", col=(0.052, 0.052, 0.050), under=(0.06, 0.055, 0.05), inlaycol=(0.52, 0.36, 0.13), ink=(0.74, 0.68, 0.55), wear=0.75, grime=1.2,
    tarncol=(0.05, 0.045, 0.04), title="SHEAR", sub="CLIPPER", maker="TONSORES · MMXXVI", sigil=("shears", 300, 300, 32),
    labels=[("IN", 120, 856, 14), ("OUT", 480, 856, 14)],
    controls=[
        dict(k="blades", x=300, y=640, len=300, angle=32),
        lamp(300, 640, ("mod", 1, 0, 1, 0), col=(1.0, 0.10, 0.04), r=18, style="jewel"),
        lamp(120, 820, ("mod", 0, 0, 1, 0), col=(1.0, 0.55, 0.12), r=11),
        lamp(480, 820, ("mod", 2, 0, 1, 0), col=(1.0, 0.55, 0.12), r=11),
        dict(k="step", x=300, y=1010, r=50, style="chicken_iron", pos=["SOFT", "HARD", "TAPE", "GLASS"], span=120, v=0, label="EDGE", ldy=60, lr=44, psize=14, pid="sr_type"),
        dict(k="knob", x=110, y=1260, r=44, style="iron_knurl", v=0.33, label="INPUT", pid="sr_input"),
        dict(k="knob", x=300, y=1300, r=56, style="iron_knurl", v=0.9, label="CEILING", pid="sr_ceil"),
        dict(k="knob", x=490, y=1260, r=44, style="iron_knurl", v=0.5, label="OUTPUT", pid="sr_output"),
        dict(k="knob", x=300, y=1560, r=36, style="bakelite_red", v=0.0, label="SHATTER", pid="sr_shatter"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="sr_in"),
    ]))

# ---------- 19 WINGS: two wing meters ----------
WINGS = finish(dict(
    name="WINGS", tag="wg", mid=19, concept="The Spread Wings", focal="two fan-shaped meters spread like wings from one heart",
    mat="lacquer", col=(0.008, 0.028, 0.030), under=(0.06, 0.055, 0.05), inlaycol=(0.56, 0.39, 0.14), ink=(0.62, 0.55, 0.40), wear=0.7,
    title="WINGS", sub="STEREO", maker="ALAE · MMXXVI", sigil=("wings", 300, 300, 32),
    controls=[
        dict(k="meter", id="left", style="fan", shape="fan", zf=0.25, nz=0.42, nw=4.5, ncol="blackiron", pivot=(288, 760), fan=(34, 212, -88, -6), nl=196, a0=-82, a1=-12, v=0.8,
             dial=dict(base=(0.58, 0.52, 0.40), ink=(0.10, 0.07, 0.04), lo=-1, hi=1, curve=0, rs=178, marks=[(-1, "-1"), (0, "0"), (1, "+1")], minor=[-0.75, -0.5, -0.25, 0.25, 0.5, 0.75],
                       red=None, texts=[("PHASE", 190, 700, 14)], seed=19), pcap=12, src=("mod", 0, -1, 1, 0), flicker=False),
        dict(k="meter", id="right", style="fan", shape="fan", zf=0.25, nz=0.42, nw=4.5, ncol="blackiron", pivot=(312, 760), fan=(34, 212, 6, 88), nl=196, a0=12, a1=82, v=0.2,
             dial=dict(base=(0.58, 0.52, 0.40), ink=(0.10, 0.07, 0.04), lo=0, hi=1, curve=0, rs=178, marks=[(0, "0"), (0.5, ""), (1, "1")], minor=[0.25, 0.75],
                       red=None, texts=[("FLAP", 410, 700, 14)], seed=20), pcap=12, src=("mod", 1, 0, 1, 0), flicker=False),
        dict(k="knob", x=300, y=1060, r=62, style="iron_knurl", v=0.5, label="WIDTH", nums=["0", "", "100", "", "200"], numr=38, nsize=14, pid="wg_width"),
        dict(k="knob", x=120, y=1330, r=36, style="bakelite", v=0.0, label="BASS", pid="wg_bass"),
        dict(k="knob", x=300, y=1330, r=36, style="pewter", v=0.15, label="RATE", pid="wg_rate"),
        dict(k="knob", x=480, y=1330, r=36, style="bone", v=0.0, label="FLAP", pid="wg_flap"),
        dict(k="button", x=300, y=1560, r=30, style="pewter_key", lit=0.0, label="MONO", ldy=50, pid="wg_mono"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="wg_in"),
    ]))

# ---------- 20 ABSOLVE: the confession board ----------
AB_BOX = (66, 430, 534, 760)
def _board_lamps():
    out = []; x0, y0, x1, y1 = AB_BOX
    for i in range(16):
        for j in range(4):
            r = 3 - j; col = (1.0, 0.45, 0.08) if r < 2 else (1.0, 0.16, 0.05) if r == 2 else (1.0, 0.06, 0.03)
            out.append(lamp(x0 + (x1 - x0) * (i + 0.5) / 16, y0 + (y1 - y0) * (j + 0.5) / 4, ("cut", i, 3 * r, 3 * r + 3, 0), col=col, r=9))
    return out
ABSOLVE = finish(dict(
    name="ABSOLVE", tag="ab", mid=20, concept="The Confession Board", focal="a brass board of sixty-four lamps, sixteen bands of sins confessed",
    mat="wood", col=(0.040, 0.028, 0.022), under=(0.05, 0.04, 0.03), inlaycol=(0.56, 0.39, 0.14), ink=(0.60, 0.45, 0.22), wear=0.6,
    title="ABSOLVE", tsize=56, sub="RESONANCE", maker="POENITENTIARIA · MMXXVI", sigil=("dove", 300, 300, 32),
    labels=[("LOW", 90, 806, 13), ("HIGH", 506, 806, 13), ("dB CUT", 300, 806, 13)],
    controls=[
        dict(k="board", box=AB_BOX, cols=16),
        *_board_lamps(),
        dict(k="knob", x=300, y=1050, r=60, style="walnut_brass", v=0.4, label="DEPTH", nums=["0", "", "50", "", "100"], numr=38, nsize=14, pid="ab_depth"),
        dict(k="knob", x=110, y=1330, r=36, style="pewter", v=0.5, label="SPEED", pid="ab_speed"),
        dict(k="step", x=300, y=1330, r=40, style="chicken_bone", pos=["FULL", "LOW", "MID", "HIGH"], span=120, v=0, label="FOCUS", ldy=60, lr=40, psize=13, pid="ab_focus"),
        dict(k="knob", x=490, y=1330, r=36, style="pewter", v=0.5, label="SHARP", pid="ab_sharp"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="ab_in"),
    ]))

# ---------- 21 PILGRIM: the road and the lantern ----------
PILGRIM = finish(dict(
    name="PILGRIM", tag="pg", mid=21, concept="The Pilgrim's Road", focal="a cobbled road running to a star, a small lantern walking away down it with distance",
    mat="enamel", col=(0.050, 0.035, 0.017), under=(0.06, 0.05, 0.04), inlaycol=(0.56, 0.39, 0.14), ink=(0.62, 0.50, 0.30), wear=0.75,
    title="PILGRIM", tsize=56, sub="DISTANCE", maker="PEREGRINI · MMXXVI", sigil=("pilgrim", 300, 300, 30),
    controls=[
        dict(k="road", x=300, yv=440, ybot=920, wb=420, lantern=(300, 880),
             anim=dict(mode="move", dx=0, dy=-400, s1=0.32, n=32, box=(236, 404, 364, 900), src=("mod", 0, 0, 1, 0))),
        dict(k="knob", x=300, y=1100, r=66, style="iron_knurl", v=0.0, label="DISTANCE", nums=["NEAR", "", "", "", "FAR"], numr=44, nsize=13, pid="pg_distance"),
        dict(k="knob", x=130, y=1360, r=40, style="pewter", v=0.5, label="AIR", pid="pg_air"),
        dict(k="knob", x=470, y=1360, r=40, style="bone", v=0.0, label="WANDER", pid="pg_wander"),
        dict(k="hslider", y=1580, x0=190, x1=505, cw=40, ch=56, style="brass_guide", v=0.5, label="SIDE", lx=110, pid="pg_side"),
        dict(k="toggle", x=300, y=1790, v=1, up="IN", dn="OUT", pid="pg_in"),
    ]))

FIFTEEN = [VEIL, HUSH, UNDERTOW, MEASURE, VIGIL, STRIKE, CHOIR, ECHOES, GILDING, SHACKLE, COVENANT, SHEAR, WINGS, ABSOLVE, PILGRIM]
