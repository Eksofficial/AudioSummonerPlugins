"""Any kit console's page as a 3D plate, built in Blender 5.3 from the window's own layout and rendered with Cycles.

The window writes its layout with the screenshot tool (SK_LAYOUT=<file>, from sk::con::Console::dumpLayout): the panels, wells,
keys, dials, screens and faders that sit on the plate, in logical window pixels. This script models exactly those (1 Blender
unit = 1 logical pixel, x right, y up = -window y, z towards the camera) in Prism's clean, flat look (four soft lights, no cast
shadows, no grime) and renders the bare plate (base) or the plate with every key lit and the fader thumbs (lit). make_plates.py
turns the renders into the plugin's Assets/. Started from Prism's own scene (prism_scene.py, kept with the project's files).

  python3 -I console_scene.py --layout page0.json --out out/light_base --skin light --plate base [--samples 64] [--scale 2]
"""
import sys, os, math, argparse, json
import bpy, bmesh
import numpy as np
from mathutils import Vector
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("--out", required=True)
ap.add_argument("--samples", type=int, default=96)
ap.add_argument("--scale", type=float, default=2.0)        # output pixels per logical pixel
ap.add_argument("--region", default="")                    # x,y,w,h in logical px: render only this part (tests)
ap.add_argument("--skin", default="light", choices=["light", "dark"])   # dark: pass a SK_DARK=1 screenshot as --shot
ap.add_argument("--plate", default="base", choices=["base", "lit"])   # the plugin's 3D look: base = the bare plate (no live parts), lit = every key lit and the fader thumbs
ap.add_argument("--layout", required=True)                # the page as the plugin lays it out (the screenshot tool with SK_LAYOUT)
args = ap.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:])
args.clean = True                                          # the look Kristoff chose for Prism (2.26): clean and flat
os.makedirs(args.out, exist_ok=True)

LAYOUT = json.load(open(args.layout))
W, H = int(LAYOUT.get("w", 900)), int(LAYOUT.get("h", 624))
DARK = args.skin == "dark"
PLATE = args.plate

FONT_MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT_CREDIT = REPO + "/Common/Fonts/IMFellEnglishItalic.ttf"
if not os.path.exists(FONT_CREDIT):
    FONT_CREDIT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fonts", "IMFellEnglishItalic.ttf")

# ----------------------------------------------------------------------------------------------- scene
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
rng = np.random.default_rng(7)

def srgb(hexv, a=1.0):
    c = [((hexv >> s) & 255) / 255.0 for s in (16, 8, 0)]
    lin = [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c]
    return (*lin, a)

def P(x, y):  # window px -> blender
    return (x, -y)

# ----------------------------------------------------------------------------------------------- materials
def new_mat(name):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes): nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    return m, nt, out

def node(nt, kind, **kw):
    n = nt.nodes.new(kind)
    for k, v in kw.items():
        if k in n.inputs: n.inputs[k].default_value = v
        else: setattr(n, k, v)
    return n

def link(nt, a, b): nt.links.new(a, b)

def noise(nt, scale, detail=6.0, rough=0.55, coord=None, dim="3D"):
    n = node(nt, "ShaderNodeTexNoise", noise_dimensions=dim)
    n.inputs["Scale"].default_value = scale; n.inputs["Detail"].default_value = detail; n.inputs["Roughness"].default_value = rough
    if coord is not None: link(nt, coord, n.inputs["Vector"])
    return n

def ramp(nt, src, stops):
    r = node(nt, "ShaderNodeValToRGB")
    els = r.color_ramp.elements
    els[0].position, els[0].color = stops[0][0], (stops[0][1],) * 3 + (1,)
    els[1].position, els[1].color = stops[-1][0], (stops[-1][1],) * 3 + (1,)
    for p, v in stops[1:-1]:
        e = els.new(p); e.color = (v,) * 3 + (1,)
    link(nt, src, r.inputs["Fac"])
    return r

def mathn(nt, op, a, b=None, clamp=False):
    n = node(nt, "ShaderNodeMath", operation=op, use_clamp=clamp)
    for i, v in enumerate((a, b)):
        if v is None: continue
        if isinstance(v, (int, float)): n.inputs[i].default_value = v
        else: link(nt, v, n.inputs[i])
    return n.outputs[0]

def mixcol(nt, fac, a, b, blend="MIX"):
    n = node(nt, "ShaderNodeMix", data_type="RGBA", blend_type=blend)
    for sock, v in ((n.inputs[0], fac), (n.inputs[6], a), (n.inputs[7], b)):
        if isinstance(v, (int, float)): sock.default_value = v
        elif isinstance(v, tuple): sock.default_value = v
        else: link(nt, v, sock)
    return n.outputs[2]

def aged_paint(name, base, rough=(0.32, 0.55), wear_metal=0x4d4a45, grime=0x3a3226, peel=0.06, wear=1.0, dirt=1.0,
               metallic=0.0, coat=0.0, subsurf=0.0, emission=None, emis_str=0.0, printed=0.0):
    """Painted / enamelled surface: roughness that varies, orange peel, fingerprints, scratches,
    edge wear down to bare metal on raised corners, grime and soot in the crevices."""
    if args.clean: wear = 0.0; dirt = 0.0; peel = min(peel, 0.01); rough = (sum(rough) * 0.5,) * 2   # one even sheen, no blotches
    m, nt, out = new_mat(name)
    bs = node(nt, "ShaderNodeBsdfPrincipled")
    link(nt, bs.outputs[0], out.inputs["Surface"])
    tc = node(nt, "ShaderNodeTexCoord")
    obj = tc.outputs["Object"]; gen = tc.outputs["Generated"]
    pos = node(nt, "ShaderNodeNewGeometry").outputs["Position"]
    # large mottling of the paint
    mott = noise(nt, 0.012, 4, 0.6, pos)
    blot = ramp(nt, mott.outputs["Fac"], [(0.3, 0.0), (0.7, 1.0)])
    basesrc = srgb(base)
    if printed:
        # the plugin's own drawing as the paint colour: window px from the object's position
        sp = node(nt, "ShaderNodeSeparateXYZ"); link(nt, pos, sp.inputs[0])
        cxyz = node(nt, "ShaderNodeCombineXYZ")
        link(nt, mathn(nt, "DIVIDE", sp.outputs[0], float(W)), cxyz.inputs[0])
        link(nt, mathn(nt, "ADD", 1.0, mathn(nt, "DIVIDE", sp.outputs[1], float(H))), cxyz.inputs[1])
        ptex = node(nt, "ShaderNodeTexImage", image=SHOT_IMG, interpolation="Cubic", extension="EXTEND")
        link(nt, cxyz.outputs[0], ptex.inputs[0])
        basesrc = ptex.outputs[0]
        if emis_str:
            link(nt, ptex.outputs[0], bs.inputs["Emission Color"]); bs.inputs["Emission Strength"].default_value = emis_str
    basec = mixcol(nt, mathn(nt, "MULTIPLY", blot.outputs[0], 0.22 * dirt), basesrc, srgb(grime))
    # grime in crevices (ambient occlusion) and soot specks
    ao = node(nt, "ShaderNodeAmbientOcclusion", samples=8)
    ao.inputs["Distance"].default_value = 12.0
    cav = mathn(nt, "SUBTRACT", 1.0, ao.outputs["AO"], clamp=True)
    grn = noise(nt, 0.12, 5, 0.6, pos)
    gmask = mathn(nt, "MULTIPLY", mathn(nt, "POWER", cav, 0.6), mathn(nt, "MULTIPLY", grn.outputs["Fac"], 2.4 * dirt), clamp=True)
    basec = mixcol(nt, gmask, basec, srgb(grime))
    # edge wear: bevel normal against the true normal finds the raised corners
    bev = node(nt, "ShaderNodeBevel", samples=8); bev.inputs["Radius"].default_value = 1.2
    geo = node(nt, "ShaderNodeNewGeometry")
    dp = node(nt, "ShaderNodeVectorMath", operation="DOT_PRODUCT")
    link(nt, bev.outputs[0], dp.inputs[0]); link(nt, geo.outputs["Normal"], dp.inputs[1])
    edge = mathn(nt, "SUBTRACT", 1.0, dp.outputs["Value"])
    edge = mathn(nt, "MULTIPLY", edge, 14.0)
    wn = noise(nt, 0.9, 10, 0.75, pos)
    wmask = mathn(nt, "SUBTRACT", mathn(nt, "MULTIPLY", edge, wn.outputs["Fac"]), 0.45)
    wmask = mathn(nt, "MULTIPLY", wmask, 4.0 * wear, clamp=True)
    # fine scratches: stretched noise
    sc = node(nt, "ShaderNodeMapping"); sc.inputs["Scale"].default_value = (0.08, 3.5, 1.0)
    sc.inputs["Rotation"].default_value = (0, 0, float(rng.uniform(0, 3.1)))
    link(nt, pos, sc.inputs["Vector"])
    scn = noise(nt, 2.0, 2, 0.5, sc.outputs[0])
    scr = ramp(nt, scn.outputs["Fac"], [(0.66, 0.0), (0.69, 1.0)])
    sc2 = mathn(nt, "MULTIPLY", scr.outputs[0], ramp(nt, noise(nt, 0.05, 2, 0.5, pos).outputs["Fac"], [(0.5, 0.0), (0.65, 1.0)]).outputs[0])
    scr_m = mathn(nt, "MULTIPLY", sc2, 0.5 * wear)
    wmask = mathn(nt, "MAXIMUM", wmask, scr_m)
    basec = mixcol(nt, wmask, basec, srgb(wear_metal))
    link(nt, basec, bs.inputs["Base Color"])
    link(nt, mathn(nt, "ADD", metallic, mathn(nt, "MULTIPLY", wmask, 0.85 - metallic)), bs.inputs["Metallic"])
    # roughness: base range, fingerprints (smudges), worn bits shinier, grime rougher
    rn = noise(nt, 0.06, 5, 0.6, pos)
    rr = ramp(nt, rn.outputs["Fac"], [(0.25, rough[0]), (0.75, rough[1])])
    vor = node(nt, "ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE"); vor.inputs["Scale"].default_value = 0.11
    dist = node(nt, "ShaderNodeMapping"); dist.inputs["Scale"].default_value = (1, 1, 1)
    wobble = noise(nt, 0.25, 3, 0.5, pos)
    off = node(nt, "ShaderNodeVectorMath", operation="SCALE"); off.inputs["Scale"].default_value = 6.0
    link(nt, wobble.outputs["Color"], off.inputs[0])
    addv = node(nt, "ShaderNodeVectorMath", operation="ADD"); link(nt, pos, addv.inputs[0]); link(nt, off.outputs[0], addv.inputs[1])
    link(nt, addv.outputs[0], vor.inputs["Vector"])
    ridges = node(nt, "ShaderNodeMath", operation="SINE"); link(nt, mathn(nt, "MULTIPLY", vor.outputs["Distance"], 60.0), ridges.inputs[0])
    fpm = ramp(nt, noise(nt, 0.03, 2, 0.5, pos).outputs["Fac"], [(0.58, 0.0), (0.66, 1.0)])
    fp = mathn(nt, "MULTIPLY", mathn(nt, "MULTIPLY", ridges.outputs[0], fpm.outputs[0]), 0.0 if args.clean else 0.12)
    rough_o = mathn(nt, "ADD", rr.outputs[0], fp)
    rough_o = mathn(nt, "SUBTRACT", rough_o, mathn(nt, "MULTIPLY", wmask, 0.15))
    rough_o = mathn(nt, "ADD", rough_o, mathn(nt, "MULTIPLY", gmask, 0.25), clamp=True)
    link(nt, rough_o, bs.inputs["Roughness"])
    # orange peel and chipped paint edges as bump
    peeln = noise(nt, 1.3, 3, 0.5, pos)
    bump = node(nt, "ShaderNodeBump"); bump.inputs["Strength"].default_value = peel; bump.inputs["Distance"].default_value = 0.4
    hgt = mathn(nt, "ADD", peeln.outputs["Fac"], mathn(nt, "MULTIPLY", wmask, -0.6))
    hgt = mathn(nt, "ADD", hgt, mathn(nt, "MULTIPLY", scr_m, -0.8))
    link(nt, hgt, bump.inputs["Height"])
    link(nt, bump.outputs[0], bs.inputs["Normal"])
    if coat:
        bs.inputs["Coat Weight"].default_value = coat; bs.inputs["Coat Roughness"].default_value = 0.18
    if subsurf:
        bs.inputs["Subsurface Weight"].default_value = subsurf; bs.inputs["Subsurface Radius"].default_value = (1.0, 0.8, 0.6)
        bs.inputs["Subsurface Scale"].default_value = 1.2
    if emission is not None and not printed:
        bs.inputs["Emission Color"].default_value = srgb(emission); bs.inputs["Emission Strength"].default_value = emis_str
    return m

def metal(name, base, rough=0.28, aniso=0.0, brushed_scale=0.0, wear=0.6, metallic=1.0, coat=0.0):
    if args.clean: wear = 0.0
    m, nt, out = new_mat(name)
    bs = node(nt, "ShaderNodeBsdfPrincipled"); link(nt, bs.outputs[0], out.inputs["Surface"])
    bs.inputs["Metallic"].default_value = metallic
    if coat: bs.inputs["Coat Weight"].default_value = coat; bs.inputs["Coat Roughness"].default_value = 0.12
    pos = node(nt, "ShaderNodeNewGeometry").outputs["Position"]
    rn = noise(nt, 0.2, 6, 0.6, pos)
    rr = ramp(nt, rn.outputs["Fac"], [(0.3, rough * 0.8), (0.7, rough * 1.35)])
    ao = node(nt, "ShaderNodeAmbientOcclusion", samples=8); ao.inputs["Distance"].default_value = 3.0
    cav = mathn(nt, "SUBTRACT", 1.0, ao.outputs["AO"], clamp=True)
    col = mixcol(nt, mathn(nt, "MULTIPLY", cav, 1.5 * wear, clamp=True), srgb(base), srgb(0x2a2621))
    tarn = noise(nt, 0.08, 4, 0.6, pos)
    col = mixcol(nt, mathn(nt, "MULTIPLY", ramp(nt, tarn.outputs["Fac"], [(0.55, 0.0), (0.8, 1.0)]).outputs[0], 0.25 * wear), col, srgb(0x8a7a5a))
    link(nt, col, bs.inputs["Base Color"])
    link(nt, mathn(nt, "ADD", rr.outputs[0], mathn(nt, "MULTIPLY", cav, 0.3)), bs.inputs["Roughness"])
    if brushed_scale:
        # concentric lathe marks: rings round the object's own centre
        tc = node(nt, "ShaderNodeTexCoord").outputs["Object"]
        sep = node(nt, "ShaderNodeSeparateXYZ"); link(nt, tc, sep.inputs[0])
        rad = mathn(nt, "SQRT", mathn(nt, "ADD", mathn(nt, "MULTIPLY", sep.outputs[0], sep.outputs[0]), mathn(nt, "MULTIPLY", sep.outputs[1], sep.outputs[1])))
        cmb = node(nt, "ShaderNodeCombineXYZ"); link(nt, mathn(nt, "MULTIPLY", rad, brushed_scale), cmb.inputs[0])
        rings = noise(nt, 1.0, 2, 0.5, None, "1D")
        link(nt, mathn(nt, "MULTIPLY", rad, brushed_scale), rings.inputs["W"])
        bump = node(nt, "ShaderNodeBump"); bump.inputs["Strength"].default_value = 0.35; bump.inputs["Distance"].default_value = 0.3
        link(nt, rings.outputs["Fac"], bump.inputs["Height"]); link(nt, bump.outputs[0], bs.inputs["Normal"])
        bs.inputs["Anisotropic"].default_value = aniso
    return m

def plastic(name, base, rough=0.45, sss=0.0, emission=None, estr=0.0, coat=0.0):
    return aged_paint(name, base, rough=(rough * 0.85, rough * 1.2), wear_metal=base, peel=0.02, wear=0.15, dirt=0.7,
                      subsurf=sss, emission=emission, emis_str=estr, coat=coat)

def emissive(name, hexv, strength):
    m, nt, out = new_mat(name)
    e = node(nt, "ShaderNodeEmission"); e.inputs["Color"].default_value = srgb(hexv); e.inputs["Strength"].default_value = strength
    link(nt, e.outputs[0], out.inputs["Surface"]); return m

SHOT_IMG = bpy.data.images.new("no print", 4, 4)          # nothing is printed from a screenshot in the clean look

def screen_mat(name, strength=1.15, gloss=0.0):
    """The plugin's own drawing (uv into the screenshot) lit from behind, under a matt black base."""
    m, nt, out = new_mat(name)
    tex = node(nt, "ShaderNodeTexImage", image=SHOT_IMG, interpolation="Cubic", extension="EXTEND")
    uv = node(nt, "ShaderNodeUVMap"); link(nt, uv.outputs[0], tex.inputs[0])
    e = node(nt, "ShaderNodeEmission"); e.inputs["Strength"].default_value = strength
    link(nt, tex.outputs[0], e.inputs["Color"])
    d = node(nt, "ShaderNodeBsdfPrincipled"); d.inputs["Base Color"].default_value = srgb(0x07090b); d.inputs["Roughness"].default_value = 0.5
    d.inputs["Specular IOR Level"].default_value = 0.04          # the phosphor itself is matt: the glass above gives the reflection
    add = node(nt, "ShaderNodeAddShader"); link(nt, e.outputs[0], add.inputs[0]); link(nt, d.outputs[0], add.inputs[1])
    link(nt, add.outputs[0], out.inputs["Surface"])
    return m

def glass_mat(name, rough=0.015, tint=0xf4f8ff, dirt=0.12):
    if args.clean: dirt = 0.0
    m, nt, out = new_mat(name)
    bs = node(nt, "ShaderNodeBsdfPrincipled"); link(nt, bs.outputs[0], out.inputs["Surface"])
    bs.inputs["Base Color"].default_value = srgb(tint); bs.inputs["Transmission Weight"].default_value = 1.0
    bs.inputs["IOR"].default_value = 1.5
    bs.inputs["Specular IOR Level"].default_value = 0.12          # an anti-glare coated glass: it still catches the light, softly
    pos = node(nt, "ShaderNodeNewGeometry").outputs["Position"]
    smudge = ramp(nt, noise(nt, 0.012, 4, 0.6, pos).outputs["Fac"], [(0.5, rough), (0.8, rough + 0.3 * dirt)])
    dust = ramp(nt, noise(nt, 2.5, 2, 0.5, pos).outputs["Fac"], [(0.78, 0.0), (0.82, 0.12 * dirt)])
    link(nt, mathn(nt, "ADD", smudge.outputs[0], dust.outputs[0]), bs.inputs["Roughness"])
    m.surface_render_method = "BLENDED" if hasattr(m, "surface_render_method") else None
    return m

M = {}
M["back"] = aged_paint("powder coat", 0x25221f, rough=(0.55, 0.8), wear_metal=0x55514b, grime=0x15130f, peel=0.12, wear=0.5)
M["cream"] = aged_paint("cream enamel", 0xd8d2c4, rough=(0.30, 0.55), wear_metal=0x6d6860, grime=0x5b4e3c, peel=0.07, coat=0.25, dirt=1.5, wear=1.4)
M["well"] = aged_paint("well enamel", 0x9b988e, rough=(0.45, 0.7), wear_metal=0x5e5a54, grime=0x4a4236, peel=0.08)
M["slot"] = aged_paint("key slot", 0x5f5a50, rough=(0.5, 0.7), wear_metal=0x3e3a35, grime=0x201c17, peel=0.05, wear=0.3)
M["ring"] = aged_paint("black collar", 0x141618, rough=(0.38, 0.6), wear_metal=0x55595e, grime=0x0b0b0b, peel=0.04, wear=0.8)
M["bezel"] = aged_paint("screen bezel", 0x0b0d10, rough=(0.3, 0.5), wear_metal=0x4a4e54, grime=0x050505, peel=0.03, wear=0.6)
M["cap"] = metal("knob cap", 0xe6ebf2, rough=0.32, aniso=0.0, brushed_scale=0.9, wear=0.5, metallic=0.3, coat=0.35)
M["pointer"] = aged_paint("pointer paint", 0x4a5668, rough=(0.45, 0.6), wear=0.2, peel=0.0)
M["ink"] = aged_paint("ink", 0x4b473d, rough=(0.5, 0.7), wear=0.0, dirt=0.0, peel=0.0)
M["inkdim"] = aged_paint("ink dim", 0x6f6a5d, rough=(0.5, 0.7), wear=0.0, dirt=0.0, peel=0.0)
M["tick"] = aged_paint("tick paint", 0x62748a, rough=(0.45, 0.6), wear=0.2, dirt=0.3, peel=0.0)
M["screw"] = metal("nickel screw", 0xb9b6ae, rough=0.3, wear=1.0)
M["keycap"] = plastic("key cap", 0xe9e3d6, rough=0.42, sss=0.08)
M["credit"] = aged_paint("credit ink", 0x8a8272, rough=(0.4, 0.6), wear=0.0, dirt=0.0, peel=0.0)
M["thumb"] = plastic("strip thumb", 0xf0ebe0, rough=0.35, sss=0.05)
M["helpkey"] = plastic("help key", 0x15171a, rough=0.3, coat=0.6)
M["helpink"] = emissive("help ink", 0xe6eef5, 0.9)
M["screen"] = screen_mat("screen")
M["lcd"] = screen_mat("readout", 1.1)
M["led_arc"] = screen_mat("led arc", 1.5)
M["glass"] = glass_mat("screen glass")
if PLATE:                                                   # the plugin draws every screen, arc and fill itself: here they are dark glass
    blackface = plastic("screen off", 0x07090b, rough=0.5)
    M["screen"] = M["lcd"] = M["led_arc"] = blackface
M["smoke"] = aged_paint("led channel", 0x0c0e12, rough=(0.2, 0.35), wear=0.0, dirt=0.2, peel=0.0)
if DARK:
    slate = aged_paint("slate print", 0x2b2e33, rough=(0.38, 0.62), wear_metal=0x5a5650, grime=0x0d0c0b, peel=0.07, coat=0.15,
                       dirt=0.6, wear=0.9, printed=0.0 if args.clean else 1.0)
    M["cream"] = M["back"] = M["well"] = slate
    if args.clean:
        # clean: the panels are one flat slate; the window behind them keeps the dark skin's own smooth ember gradient
        # (printed from the plugin's drawing, which is smooth there), with no grime
        M["back"] = aged_paint("dark back", 0x1b1c20, rough=(0.5, 0.7), peel=0.0)   # make_plates.py gives it the 2.26.2 grey, row by row
    M["keycap"] = aged_paint("dark key cap", 0x2f3238, rough=(0.36, 0.5), wear_metal=0x55524c, peel=0.02, wear=0.2, dirt=0.4,
                             printed=0.0 if args.clean else 1.0)
    M["cap"] = metal("dark knob cap", 0x2a2b30, rough=0.34, brushed_scale=0.9, wear=0.4, metallic=0.55, coat=0.4)
    M["pointer"] = aged_paint("pointer paint light", 0xece6da, rough=(0.4, 0.55), wear=0.1, peel=0.0, emission=0xece6da, emis_str=0.15)
    M["screw"] = metal("rusted nail", 0x6d655b, rough=0.55, wear=1.2)
    M["slot"] = aged_paint("key slot dark", 0x15161a, rough=(0.5, 0.7), wear_metal=0x3e3a35, grime=0x080808, peel=0.05, wear=0.3)
    M["thumb"] = plastic("strip thumb", 0xece8e0, rough=0.35, sss=0.05)

def lit_key_mat(hexv, strength):
    return plastic("lit key %06x" % hexv, hexv, rough=0.35, sss=0.3, emission=hexv, estr=strength)

# ----------------------------------------------------------------------------------------------- geometry
COLL = bpy.data.collections.new("Console"); scene.collection.children.link(COLL)

def add_obj(name, me, mat):
    ob = bpy.data.objects.new(name, me); COLL.objects.link(ob)
    if mat is not None:
        if isinstance(mat, (list, tuple)):
            for mm in mat: me.materials.append(mm)
        else: me.materials.append(mat)
    return ob

def rrect_outline(x, y, w, h, r, seg=10):
    r = max(0.0, min(r, w * 0.5 - 0.01, h * 0.5 - 0.01))
    pts = []
    if r <= 0.01:
        return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    for cx, cy, a0 in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)):
        for i in range(seg + 1):
            a = math.radians(a0 + 90 * i / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts

def prism_mesh(name, outline_px, z0, z1, mat, bevel=0.8, segs=3, uv_rect=None):
    """An extruded slab from an outline in window px, beveled (angle-limited). uv_rect maps the top into the screenshot."""
    bm = bmesh.new()
    vb = [bm.verts.new((px, -py, z0)) for px, py in outline_px]
    vt = [bm.verts.new((px, -py, z1)) for px, py in outline_px]
    n = len(vb)
    bm.faces.new(list(reversed(vb)))
    top = bm.faces.new(vt)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((vb[i], vb[j], vt[j], vt[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)   # outward, or the glass slabs reflect everything at an angle
    me = bpy.data.meshes.new(name)
    if uv_rect is not None:
        uvl = bm.loops.layers.uv.new("UVMap")
        for f in bm.faces:
            for l in f.loops:
                px, py = l.vert.co.x, -l.vert.co.y
                l[uvl].uv = (px / W, 1.0 - py / H)
    bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    ob = add_obj(name, me, mat)
    if bevel > 0:
        md = ob.modifiers.new("Bevel", "BEVEL"); md.width = bevel; md.segments = segs; md.limit_method = "ANGLE"
        md.angle_limit = math.radians(35); md.harden_normals = True; md.use_clamp_overlap = True
    return ob

def frame(name, r, inset, z0, z1, mat, rad=6.0, bevel=0.5):
    """A rounded frame (a bezel with a hole), so what sits in the hole shows."""
    x, y, w, h = r
    o = rrect_outline(x, y, w, h, rad, 10)
    i = rrect_outline(x + inset, y + inset, w - 2 * inset, h - 2 * inset, max(0.3, rad - inset), 10)
    if len(o) != len(i): i = rrect_outline(x + inset, y + inset, w - 2 * inset, h - 2 * inset, rad * 0.999 if rad - inset < 0.3 else rad - inset, 10)
    bm = bmesh.new()
    ob_ = [bm.verts.new((p_[0], -p_[1], z0)) for p_ in o]; ot = [bm.verts.new((p_[0], -p_[1], z1)) for p_ in o]
    ib = [bm.verts.new((p_[0], -p_[1], z0)) for p_ in i]; it = [bm.verts.new((p_[0], -p_[1], z1)) for p_ in i]
    n = len(o)
    for k in range(n):
        j = (k + 1) % n
        bm.faces.new((ob_[k], ob_[j], ot[j], ot[k]))       # outer wall
        bm.faces.new((it[k], it[j], ib[j], ib[k]))         # inner wall
        bm.faces.new((ot[k], ot[j], it[j], it[k]))         # top
        bm.faces.new((ib[k], ib[j], ob_[j], ob_[k]))       # bottom
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p_ in me.polygons: p_.use_smooth = True
    obj = add_obj(name, me, mat)
    if bevel > 0:
        md = obj.modifiers.new("Bevel", "BEVEL"); md.width = bevel; md.segments = 3; md.limit_method = "ANGLE"
        md.angle_limit = math.radians(35); md.harden_normals = True; md.use_clamp_overlap = True
    return obj

def rbox(name, r, z0, z1, mat, rad=6.0, bevel=0.8, segs=3, uv=False):
    x, y, w, h = r
    return prism_mesh(name, rrect_outline(x, y, w, h, rad), z0, z1, mat, bevel, segs, (x, y, w, h) if uv else None)

def ring_outline(cx, cy, r, n=128):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]

def cyl(name, cx, cy, r, z0, z1, mat, bevel=0.6, segs=3, n=128, uv=False):
    ob = prism_mesh(name, ring_outline(cx, cy, r, n), z0, z1, mat, bevel, segs, (0, 0, 0, 0) if uv else None)
    if not uv:   # origin at the centre, so object-space patterns (lathe rings) turn round it
        for v in ob.data.vertices: v.co.x -= cx; v.co.y += cy
        ob.location = (cx, -cy, 0)
    return ob

def annulus_sector(name, cx, cy, r0, r1, a0, a1, z, mat, n=96, uv=True):
    """A flat ring piece (angles in the dial's sense: 0 = up, clockwise)."""
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap") if uv else None
    steps = max(2, int(n * abs(a1 - a0) / (2 * math.pi)))
    inner, outer = [], []
    for i in range(steps + 1):
        a = a0 + (a1 - a0) * i / steps
        dx, dy = math.sin(a), -math.cos(a)
        inner.append(bm.verts.new((cx + dx * r0, -(cy + dy * r0), z)))
        outer.append(bm.verts.new((cx + dx * r1, -(cy + dy * r1), z)))
    for i in range(steps):
        f = bm.faces.new((inner[i], outer[i], outer[i + 1], inner[i + 1]))
    if uv:
        for f in bm.faces:
            for l in f.loops:
                l[uvl].uv = (l.vert.co.x / W, 1.0 + l.vert.co.y / H)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    if me.polygons[0].normal.z < 0: [p.flip() for p in me.polygons]
    return add_obj(name, me, mat)

def quad_line(name, x0, y0, x1, y1, w, z0, z1, mat, bevel=0.25):
    dx, dy = x1 - x0, y1 - y0; L = math.hypot(dx, dy); nx, ny = -dy / L * w / 2, dx / L * w / 2
    pts = [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)]
    if (pts[1][0] - pts[0][0]) * (pts[2][1] - pts[1][1]) - (pts[1][1] - pts[0][1]) * (pts[2][0] - pts[1][0]) < 0: pts.reverse()
    return prism_mesh(name, pts, z0, z1, mat, bevel, 2)

_fonts = {}
def font(path):
    if path not in _fonts: _fonts[path] = bpy.data.fonts.load(path)
    return _fonts[path]

def text(name, s, x, y, h, mat, align="CENTER", z=0.0, fontpath=FONT_MONO, extrude=0.0, valign="CENTER", spacing=1.0):
    cu = bpy.data.curves.new(name, "FONT"); cu.body = s; cu.font = font(fontpath)
    cu.size = h / (1.164 if fontpath == FONT_MONO else 1.0)
    cu.align_x = align; cu.align_y = valign; cu.extrude = extrude; cu.space_character = spacing
    ob = bpy.data.objects.new(name, cu); COLL.objects.link(ob)
    ob.location = (x, -y, z + extrude); cu.materials.append(mat)
    return ob

def screw(name, x, y, z, r=2.6):
    rot = float(rng.uniform(0, math.pi))
    ob = cyl(name, x, y, r, z, z + 1.2, M["screw"], bevel=0.7, segs=4, n=48)
    s = r * 0.85
    quad_line(name + " slot", x - s * math.cos(rot), y - s * math.sin(rot), x + s * math.cos(rot), y + s * math.sin(rot), 0.7, z + 0.9, z + 1.25, M["bezel"], 0.0)
    return ob

# ----------------------------------------------------------------------------------------------- build the page
Z_PANEL = 6.0
report = {"keys": {"rects": []}, "thumbs": [], "faces": []}

# the chassis: a powder-coated back plate, slightly larger than the window
rbox("back plate", (-4, -4, W + 8, H + 8), -4, 0, M["back"], rad=4, bevel=1.5)

for i, e in enumerate(LAYOUT["panels"]):
    r = tuple(e["r"]); x, y, w, h = r
    if e["well"]:                                    # a recessed tray (the strip at the foot)
        rbox("well %d" % i, r, 0, 1.6, M["well"], rad=9, bevel=1.0)
        continue
    rbox("panel %d" % i, r, 0, Z_PANEL, M["cream"], rad=10, bevel=1.6, segs=4)
    for sx, sy in ((x + 8, y + 8), (x + w - 8, y + 8), (x + 8, y + h - 8), (x + w - 8, y + h - 8)):
        screw("panel %d screw" % i, sx, sy, Z_PANEL)

def surface_z(x, y):
    """The top of whatever the part sits on: a panel (Z_PANEL), a well (1.6) or the back plate (0)."""
    z = 0.0
    for e in LAYOUT["panels"]:
        px_, py_, pw_, ph_ = e["r"]
        if px_ - 0.5 <= x <= px_ + pw_ + 0.5 and py_ - 0.5 <= y <= py_ + ph_ + 0.5:
            z = max(z, 1.6 if e["well"] else Z_PANEL)
    return z

def screen(name, r, rad=None, depth=0.9, glass=True, z=None, mat=None, rim=1.5):
    x, y, w, h = r
    if z is None: z = surface_z(x + w * 0.5, y + h * 0.5)
    if rad is None: rad = min(11.0, h * 0.35)
    report["faces"].append([x + rim, y + rim, w - 2 * rim, h - 2 * rim, max(0.5, rad - rim), bool(glass)])
    frame(name + " bezel", (x, y, w, h), rim, z - 0.5, z + 1.6, M["bezel"], rad=rad, bevel=min(0.6, rim * 0.4))
    rbox(name, (x + rim - 0.05, y + rim - 0.05, w - 2 * rim + 0.1, h - 2 * rim + 0.1), z - 0.4, z + 1.6 - depth, mat or M["screen"], rad=max(0.5, rad - rim), bevel=0.0, uv=True)
    if glass:
        g = rbox(name + " glass", (x + rim * 0.6, y + rim * 0.6, w - 1.2 * rim, h - 1.2 * rim), z + 1.62, z + 1.9, M["glass"], rad=max(0.5, rad - rim * 0.6), bevel=0.15, segs=2)
        g.visible_shadow = False

KLIT = int(LAYOUT.get("klit", 0xb9d8ff))
def scaled(c, k): return (int(((c >> 16) & 255) * k) << 16) | (int(((c >> 8) & 255) * k) << 8) | int((c & 255) * k)

def key(name, r, lit):
    x, y, w, h = r
    z0 = surface_z(x + w * 0.5, y + h * 0.5)
    b = (x + 1, y + 1, w - 2, h - 2)
    on = PLATE == "lit"
    report["keys"]["rects"].append([x, y, w, h])
    rbox(name + " slot", b, z0 - 0.6, z0 + 0.4, M["slot"], rad=5, bevel=0.4)
    capm = lit_key_mat(lit, 1.4 if not DARK else 1.1) if on else M["keycap"]
    bx, by, bw, bh = b
    cap = (bx + 0.8, by + 0.4, bw - 1.6, bh - 2.2)
    rbox(name, cap, z0 + 0.4, z0 + 4.4, capm, rad=4.5, bevel=1.1, segs=4)
    if on:
        glow = rbox(name + " halo", (bx - 1, by - 1, bw + 2, bh + 2), z0 + 0.35, z0 + 0.45, emissive("halo %06x" % lit, lit, 0.6), rad=6, bevel=0)
        glow.visible_shadow = False

for i, e in enumerate(LAYOUT["keys"]):
    lit = int(e["lit"]) if e.get("own") else (0xf08a52 if DARK else KLIT)   # the dark look's own lit keys are ember (sk::slate::emberHi)
    if DARK: lit = scaled(lit, 0.62)
    key("key %d %s" % (i, e.get("t", "")), tuple(e["r"]), lit)

# the help button: a black domed button with a white question mark
hx, hy, hw_, hh_ = LAYOUT.get("help", [612, 21, 26, 26])
hcx, hcy = hx + hw_ * 0.5, hy + hh_ * 0.5
cyl("help key base", hcx, hcy, 13.2, Z_PANEL - 0.5, Z_PANEL + 0.6, M["slot"], bevel=0.4)
cyl("help key", hcx, hcy, 12.2, Z_PANEL + 0.6, Z_PANEL + 4.0, M["helpkey"], bevel=2.6, segs=6)
text("help mark", "?", hcx, hcy + 0.5, 15, M["helpink"], z=Z_PANEL + 4.05)

for i, e in enumerate(LAYOUT["screens"]):
    x, y, w, h = e["r"]
    big = w > 500 and h > 150
    screen("screen %d" % i, (x, y, w, h), rad=11 if big else None, depth=1.2 if big else 0.9)

# the dark look's knob: the summoning-circle (sigil) knob drawn by grimoire::sigilKnob, modelled: a shallow channel for the track
# (the plugin draws the ticks, the ember arc, the pointer and the dot) and a turned dark cap
def sigil_dial(name, cx, cy, R):
    r = R - 9.0; ir = r - 6.0
    a0d, a1d = -144.0, 144.0
    z = surface_z(cx, cy)
    annulus_sector(name + " track channel", cx, cy, r - 2.6, r + 2.6, math.radians(a0d - 4), math.radians(a1d + 4), z + 0.02, M["smoke"], uv=False)
    annulus_sector(name + " track", cx, cy, r - 1.6, r + 1.6, math.radians(a0d - 2), math.radians(a1d + 2), z + 0.06, M["led_arc"])
    hcap = 3.0 + R * 0.08
    cyl(name + " cap skirt", cx, cy, ir + 0.7, z - 0.2, z + 1.2, M["slot"], bevel=0.4)
    cyl(name + " cap", cx, cy, ir, z + 1.0, z + 1.0 + hcap, M["cap"], bevel=min(2.0, ir * 0.12), segs=6)

def dial(name, r):
    x, y, w, h = r
    valueH, labelH = 14.0, 11.0
    s = min(w, h - valueH - labelH - 2.0)
    cx, cy = x + w * 0.5, y + s * 0.5
    R = s * 0.5
    ringR, ringW, capR = R * 0.80, R * 0.17, R * 0.62
    z = surface_z(cx, cy)
    if DARK:
        sigil_dial(name, cx, cy, R)
        return
    for t in (0.0, 0.5, 1.0):                         # printed ticks at 0, 1/2 and 1
        a = math.radians(-135 + 270 * t); dx, dy = math.sin(a), -math.cos(a)
        quad_line(name + " tick", cx + dx * R * 0.86, cy + dy * R * 0.86, cx + dx * R * 1.04, cy + dy * R * 1.04, 2.2, z - 0.2, z + 0.05, M["tick"], 0)
    zc = z + 2.6                                      # the black collar with the LED channel (the plugin draws the arc)
    cyl(name + " collar", cx, cy, ringR + ringW * 0.62, z - 0.3, zc, M["ring"], bevel=0.9, segs=4)
    annulus_sector(name + " led channel", cx, cy, ringR - ringW * 0.42, ringR + ringW * 0.42, math.radians(-135), math.radians(135), zc + 0.01, M["smoke"], uv=False)
    hcap = 5.0 + R * 0.12                             # a lathe-turned aluminium cap, a soft dome (the plugin draws the pointer)
    cyl(name + " cap skirt", cx, cy, capR + 0.6, zc - 0.5, zc + hcap * 0.55, M["ring"], bevel=0.5)
    cyl(name + " cap", cx, cy, capR, zc + hcap * 0.5, zc + hcap, M["cap"], bevel=min(2.6, capR * 0.22), segs=6)
    vw = min(w, 66.0)                                 # the value window
    screen(name + " readout", (cx - vw * 0.5, y + h - valueH, vw, valueH), rad=3, depth=0.6, glass=False, mat=M["lcd"], rim=0.6)

for i, e in enumerate(LAYOUT["dials"]):
    dial("dial %d" % i, tuple(e["r"]))

# (since 2026-12-23 the plugins draw the lit channel, SkLitChannel.h, over this slot and no longer use the thumb)
# a long fader (Mix, Output, and the cards' own): a slot with the lit fill (drawn by the plugin), a thumb at the middle (lit plate), a readout
def fader(name, e):
    x, y, w, h = e["r"]
    tx, ty, tw, th = e["track"]
    z = surface_z(tx + tw * 0.5, ty + th * 0.5)
    frame(name + " slot rim", (tx - 2, ty - 2, tw + 4, th + 4), 2.0, z - 0.2, z + 1.0, M["ring"], rad=3.5, bevel=0.4)
    rbox(name + " slot", (tx, ty, tw, th), z - 0.2, z + 0.4, M["led_arc"], rad=2, bevel=0, uv=True)
    nx = tx + tw * 0.5; cy = y + h * 0.5
    report["thumbs"].append([nx - 7, cy - 11, 14, 22])
    if PLATE == "lit":
        rbox(name + " thumb", (nx - 5, cy - 9, 10, 18), z, z + 4.6, M["thumb"], rad=3, bevel=1.0, segs=4)
        for k in (-3, 0, 3):
            quad_line(name + " grip", nx - 3, cy + k, nx + 3, cy + k, 0.7, z + 4.4, z + 4.75, M["slot"], 0)
    px_, py_, pw_, ph_ = e["pill"]
    screen(name + " readout", (px_, py_, pw_, ph_), rad=3, depth=0.6, glass=True, z=z, mat=M["lcd"], rim=0.8)

for i, e in enumerate(LAYOUT["faders"]):
    fader("fader %d" % i, e)

# ----------------------------------------------------------------------------------------------- light, world, camera
world = bpy.data.worlds.new("dim studio"); scene.world = world; world.use_nodes = True
wn = world.node_tree; bg = wn.nodes["Background"]
tc = wn.nodes.new("ShaderNodeTexCoord")
sep = wn.nodes.new("ShaderNodeSeparateXYZ"); wn.links.new(tc.outputs["Generated"], sep.inputs[0])
mr = wn.nodes.new("ShaderNodeMapRange"); wn.links.new(sep.outputs[2], mr.inputs[0])
mr.inputs[1].default_value = 0.3; mr.inputs[2].default_value = 1.0
cr = wn.nodes.new("ShaderNodeValToRGB"); wn.links.new(mr.outputs[0], cr.inputs[0])
cr.color_ramp.elements[0].color = (0.006, 0.006, 0.008, 1); cr.color_ramp.elements[1].color = (0.11, 0.095, 0.08, 1)
e_ = cr.color_ramp.elements.new(0.7); e_.color = (0.05, 0.045, 0.04, 1)
wn.links.new(cr.outputs[0], bg.inputs["Color"]); bg.inputs["Strength"].default_value = 0.12

def area(name, loc, size, energy, color, sy=None):
    li = bpy.data.lights.new(name, "AREA"); li.energy = energy; li.color = color; li.shape = "RECTANGLE"; li.size = size
    if sy: li.size_y = sy
    ob = bpy.data.objects.new(name, li); COLL.objects.link(ob); ob.location = loc
    return ob

def aim(ob, target):
    d = Vector(target) - ob.location; ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()

# Prism's "flat" rig (2.26): four large soft lights in a ring high above every side (nothing straight above: it would show in every
# screen's glass), and the cool rim from behind the top edge
C = Vector((W * 0.5, -H * 0.5, 0))
rim = area("rim", (W * 0.5, 300, 250), 1200, 7.0e6, (0.6, 0.75, 1.0), sy=40); aim(rim, C)
for i in range(4):
    t = math.radians(135 - i * 90.0)
    o = area("flat ring %d" % i, (C.x + 1500 * math.cos(t), C.y + 1500 * math.sin(t), 1050), 900, 5e6, (0.93, 0.95, 1.0)); aim(o, C)

cam_d = bpy.data.cameras.new("camera"); cam = bpy.data.objects.new("camera", cam_d); COLL.objects.link(cam)
scene.camera = cam
cam_d.type = "ORTHO"; cam_d.ortho_scale = max(W, H)
cam.location = (W * 0.5, -H * 0.5, 600); cam.rotation_euler = (0, 0, 0)
cam_d.clip_start = 1; cam_d.clip_end = 2000

r = scene.render
r.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = args.samples
scene.cycles.use_adaptive_sampling = True; scene.cycles.adaptive_threshold = 0.02
scene.cycles.use_denoising = True
try: scene.cycles.denoiser = "OPENIMAGEDENOISE"
except Exception: pass
scene.cycles.max_bounces = 8; scene.cycles.transparent_max_bounces = 8
scene.cycles.blur_glossy = 1.0; scene.cycles.sample_clamp_indirect = 8.0
scene.cycles.caustics_reflective = False; scene.cycles.caustics_refractive = False
r.resolution_x = int(W * args.scale); r.resolution_y = int(H * args.scale); r.resolution_percentage = 100
scene.view_settings.view_transform = "AgX"
try: scene.view_settings.look = "AgX - Base Contrast"
except TypeError: pass
scene.view_settings.exposure = 0.55
r.image_settings.file_format = "PNG"; r.image_settings.color_depth = "16"
if args.region:
    x, y, w, h = [float(v) for v in args.region.split(",")]
    r.use_border = True; r.use_crop_to_border = True
    r.border_min_x, r.border_max_x = x / W, (x + w) / W
    r.border_min_y, r.border_max_y = 1 - (y + h) / H, 1 - y / H

# no part throws a shadow on another: the light only shades each surface by which way it faces
for o in scene.objects:
    if o.type == "MESH": o.visible_shadow = False
with open(os.path.join(args.out, "readout.json"), "w") as f: json.dump(report, f, indent=1)
r.filepath = os.path.join(args.out, "plate.png")
bpy.ops.render.render(write_still=True)
print("done", r.filepath)
