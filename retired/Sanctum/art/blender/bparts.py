"""Blender meshes and materials for Sanctum's faceplates: the plate as displaced geometry, and knobs, switches,
sliders, toggles, buttons, meters, lamps, screws and the hero pieces as real, bevelled meshes. Units are millimetres."""
import bpy, bmesh, math, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE)); sys.path.insert(0, HERE)
import sart as S
import maps as M

PX = M.PX
def mm(x, y): return ((x - M.PW / 2) / PX, (M.PH / 2 - y) / PX)
def L(px): return px / PX

# ---------------- images and materials ----------------
def image(name, a, data=True):
    a = np.asarray(a, np.float32)
    if a.ndim == 2: a = np.dstack([a, a, a])
    if a.shape[2] == 3: a = np.dstack([a, np.ones(a.shape[:2], np.float32)])
    h, w = a.shape[:2]
    im = bpy.data.images.new(name, w, h, float_buffer=True, alpha=True)
    im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel())
    im.colorspace_settings.name = "Non-Color" if data else "Linear Rec.709"
    im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel()); im.update()
    return im

def _nodes(m):
    m.use_nodes = True; nt = m.node_tree
    for n in list(nt.nodes):
        if n.type != "OUTPUT_MATERIAL": nt.nodes.remove(n)
    out = [n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"][0]
    b = nt.nodes.new("ShaderNodeBsdfPrincipled"); nt.links.new(b.outputs[0], out.inputs[0])
    return nt, b, out

def tex_node(nt, im, coords=None, box=False):
    t = nt.nodes.new("ShaderNodeTexImage"); t.image = im; t.interpolation = "Cubic"
    if box: t.projection = "BOX"; t.projection_blend = 0.75
    if coords is not None: nt.links.new(coords, t.inputs[0])
    return t

def mapped_material(name, maps, coat=0.0, coat_rough=0.25, sss=0.0, sss_col=None, box=False, scale=1.0, emission=None):
    """A Principled material driven by albedo, roughness, metalness and normal maps."""
    m = bpy.data.materials.new(name); nt, b, out = _nodes(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    co = tc.outputs["UV"] if not box else tc.outputs["Object"]
    if scale != 1.0:
        mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (scale, scale, scale); nt.links.new(co, mp.inputs[0]); co = mp.outputs[0]
    ta = tex_node(nt, maps["albedo"], co, box); nt.links.new(ta.outputs[0], b.inputs["Base Color"])
    tr = tex_node(nt, maps["rough"], co, box); nt.links.new(tr.outputs[0], b.inputs["Roughness"])
    tm = tex_node(nt, maps["metal"], co, box); nt.links.new(tm.outputs[0], b.inputs["Metallic"])
    tn = tex_node(nt, maps["normal"], co, box)
    nm = nt.nodes.new("ShaderNodeNormalMap"); nm.inputs["Strength"].default_value = 1.0
    nt.links.new(tn.outputs[0], nm.inputs["Color"]); nt.links.new(nm.outputs[0], b.inputs["Normal"])
    if coat: b.inputs["Coat Weight"].default_value = coat; b.inputs["Coat Roughness"].default_value = coat_rough
    if sss:
        b.inputs["Subsurface Weight"].default_value = sss; b.inputs["Subsurface Radius"].default_value = sss_col or (1.0, 0.55, 0.3)
        b.inputs["Subsurface Scale"].default_value = 0.6
    if emission is not None:
        b.inputs["Emission Color"].default_value = (*emission[0], 1); b.inputs["Emission Strength"].default_value = emission[1]
    return m

def part_maps(fam, col, seed, n=512):
    """Small tiling maps for the parts' materials: aged iron, bone, aged brass, and the others, each with albedo,
    roughness, metalness and normal, with scratches, tarnish and fingerprints."""
    rng = S.Rng(seed)
    col = np.array(col, np.float32)
    var = S.fbm(rng, (n, n), (4, 12, 40, 100)).astype(np.float32); g = S.blur(rng.r.randn(n, n), 0.7)
    micro = 0.4 * g
    metal = np.zeros((n, n), np.float32); rough = np.full((n, n), 0.5, np.float32)
    alb = col * (1 + 0.2 * var)[..., None]
    if fam == "brass":
        tar = np.clip(S.fbm(rng, (n, n), (4, 12, 30, 70)) * 1.2 + 0.05, 0, 0.6)
        alb = col * (1 + 0.15 * var)[..., None] * (1 - tar[..., None]) + np.array([0.12, 0.085, 0.035]) * tar[..., None]
        metal[:] = 1 - 0.2 * tar; rough = 0.28 + 0.32 * tar + 0.06 * var
    elif fam == "iron":
        ox = np.clip(S.fbm(rng, (n, n), (6, 18, 45, 100)) * 1.3 - 0.2, 0, 0.55)
        alb = col * (1 + 0.3 * var)[..., None] * (1 - ox[..., None]) + np.array([0.06, 0.03, 0.016]) * ox[..., None]
        metal[:] = 0.9 * (1 - ox); rough = 0.40 + 0.3 * ox + 0.08 * var
    elif fam == "steel":
        metal[:] = 1.0; rough = 0.30 + 0.12 * var; alb = col * (1 + 0.1 * var)[..., None]
    elif fam == "bone":
        craze = np.abs(S.blur(rng.r.randn(n, n), 10)); craze = np.clip(1 - craze / 0.006, 0, 1) ** 6
        alb = col * (1 + 0.22 * var)[..., None] * (1 - 0.3 * craze[..., None]); rough = 0.5 + 0.12 * var + 0.15 * craze; micro -= 1.5 * craze
    elif fam in ("bakelite", "lacquer", "wax", "leather", "porcelain", "velvet"):
        rough = dict(bakelite=0.45, lacquer=0.3, wax=0.55, leather=0.62, porcelain=0.25, velvet=0.95)[fam] + 0.12 * var
        if fam == "leather":
            cells = S.blur(rng.r.randn(n, n), 1.6); micro += 2.0 * np.abs(cells) / (cells.std() + 1e-9)
    sc = np.zeros((n, n), np.float32)
    from PIL import Image, ImageDraw
    im = Image.new("L", (n, n), 0); d = ImageDraw.Draw(im)
    for _ in range(int(n / 6)):
        x0, y0 = rng.r.uniform(0, n, 2); Lx = rng.r.exponential(18) + 3; a = rng.r.uniform(0, np.pi)
        d.line([(x0, y0), (x0 + Lx * np.cos(a), y0 + Lx * np.sin(a))], fill=int(rng.r.uniform(80, 255)), width=1)
    sc = np.asarray(im, np.float32) / 255
    fp = np.zeros((n, n), np.float32)
    for _ in range(2):
        cx, cy = rng.r.uniform(0.2 * n, 0.8 * n, 2); fp = np.maximum(fp, M.fingerprint(rng, (n, n), cx, cy, 0.12 * n))
    rough = np.clip(rough - 0.2 * sc - 0.15 * fp, 0.05, 1)
    if fam in ("brass", "iron", "steel"): alb = alb * (1 + 0.3 * sc)[..., None]
    micro = micro - 1.0 * sc + 0.5 * fp
    mh = S.blur(micro, 0.6) * 0.03
    gy, gx = np.gradient(mh); nz = 1 / np.sqrt(1 + gx * gx + gy * gy)
    nrm = np.dstack([0.5 - 0.5 * gx * nz, 0.5 + 0.5 * gy * nz, 0.5 + 0.5 * nz])
    tag = f"{fam}{seed}"
    return dict(albedo=image(tag + "_a", np.clip(alb, 0, 1), False), rough=image(tag + "_r", rough), metal=image(tag + "_m", metal), normal=image(tag + "_n", nrm))

_MATS = {}
def mat(key, fam, col, seed=1, **kw):
    if key not in _MATS:
        _MATS[key] = mapped_material(key, part_maps(fam, col, seed), box=True, scale=kw.pop("scale", 0.25), **kw)
    return _MATS[key]

def glass_mat(name, tint=(0.95, 0.95, 0.92), rough=0.04, emission=None):
    m = bpy.data.materials.new(name); nt, b, out = _nodes(m)
    b.inputs["Base Color"].default_value = (*tint, 1); b.inputs["Transmission Weight"].default_value = 1.0
    b.inputs["Roughness"].default_value = rough; b.inputs["IOR"].default_value = 1.5
    if emission: b.inputs["Emission Color"].default_value = (*emission[0], 1); b.inputs["Emission Strength"].default_value = emission[1]
    return m

def emit_mat(name, col, strength):
    m = bpy.data.materials.new(name); nt, b, out = _nodes(m)
    b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Emission Color"].default_value = (*col, 1); b.inputs["Emission Strength"].default_value = strength
    return m

def image_mat(name, rgba, rough=0.6, metal=0.0, emit=0.0, emit_tint=(1.0, 0.75, 0.45)):
    m = bpy.data.materials.new(name); nt, b, out = _nodes(m)
    tc = nt.nodes.new("ShaderNodeTexCoord"); t = tex_node(nt, image(name + "_img", rgba, False), tc.outputs["UV"])
    nt.links.new(t.outputs[0], b.inputs["Base Color"]); b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal
    if emit:
        mx = nt.nodes.new("ShaderNodeMix"); mx.data_type = "RGBA"; mx.blend_type = "MULTIPLY"; mx.inputs[0].default_value = 1.0
        nt.links.new(t.outputs[0], mx.inputs[6]); mx.inputs[7].default_value = (*emit_tint, 1)
        nt.links.new(mx.outputs[2], b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = emit
    return m

# ---------------- meshes ----------------
def link(obj, coll=None):
    (coll or bpy.context.scene.collection).objects.link(obj); return obj

def mesh_obj(name, verts, faces, material=None, smooth=True, uv=None):
    me = bpy.data.meshes.new(name)
    v = np.asarray(verts, np.float32); f = np.asarray(faces, np.int32)
    me.vertices.add(len(v)); me.vertices.foreach_set("co", v.ravel())
    me.loops.add(f.size); me.loops.foreach_set("vertex_index", f.ravel())
    k = f.shape[1]
    me.polygons.add(len(f)); me.polygons.foreach_set("loop_start", np.arange(0, f.size, k, dtype=np.int32))
    me.update(calc_edges=True)
    if smooth: me.shade_smooth()
    if uv is not None:
        ul = me.uv_layers.new(name="UVMap"); ul.data.foreach_set("uv", np.asarray(uv, np.float32)[f.ravel()].ravel())
    o = bpy.data.objects.new(name, me)
    if material: me.materials.append(material)
    return link(o)

def lathe(name, prof, n=128, material=None, mod=None, a0=0.0, a1=2 * math.pi, closed=True, loc=(0, 0, 0)):
    """Spin a profile [(r, z)...] round z. mod(theta, r, z) returns dr (knurls, flutes). Partial if a1-a0 < 2pi."""
    prof = np.asarray(prof, np.float32); m = len(prof)
    full = abs((a1 - a0) - 2 * math.pi) < 1e-6
    nn = n if full else n + 1
    th = np.linspace(a0, a1, n, endpoint=False) if full else np.linspace(a0, a1, nn)
    R = prof[:, 0][None, :] + (mod(th[:, None], prof[:, 0][None, :], prof[:, 1][None, :]) if mod else 0)
    R = np.broadcast_to(R, (nn, m))
    X = R * np.sin(th)[:, None]; Y = R * np.cos(th)[:, None]; Z = np.broadcast_to(prof[:, 1][None, :], R.shape)
    V = np.stack([X, Y, Z], -1).reshape(-1, 3)
    idx = np.arange(nn * m).reshape(nn, m)
    faces = []
    jr = range(nn) if full else range(nn - 1)
    for i in jr:
        i2 = (i + 1) % nn
        a, b = idx[i, :-1], idx[i, 1:]; c, d = idx[i2, 1:], idx[i2, :-1]
        faces.append(np.stack([a, d, c, b], -1))
    F = np.concatenate(faces)
    o = mesh_obj(name, V, F, material)
    o.location = loc
    me = o.data; bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free(); me.shade_smooth()
    return o

def bevel(o, w=0.08, seg=3, angle=30):
    b = o.modifiers.new("bevel", "BEVEL"); b.width = w; b.segments = seg; b.limit_method = "ANGLE"; b.angle_limit = math.radians(angle)
    b.harden_normals = False
    return o

def box(name, sx, sy, sz, loc, material=None, bw=0.1, rot=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc); o = bpy.context.object; o.name = name
    o.scale = (sx, sy, sz); bpy.ops.object.transform_apply(scale=True)
    o.rotation_euler[2] = rot
    if material: o.data.materials.append(material)
    return bevel(o, bw)

def curve_outline(name, loops, depth, material=None, bev=0.12, z=0.0):
    """Closed outlines (lists of (x,y) in mm; inner loops make holes) extruded to depth with a rounded bevel."""
    cu = bpy.data.curves.new(name, "CURVE"); cu.dimensions = "2D"; cu.fill_mode = "BOTH"
    cu.extrude = depth / 2; cu.bevel_depth = bev; cu.bevel_resolution = 3
    for lp in loops:
        sp = cu.splines.new("POLY"); sp.points.add(len(lp) - 1)
        for p, (x, y) in zip(sp.points, lp): p.co = (x, y, 0, 1)
        sp.use_cyclic_u = True
    o = bpy.data.objects.new(name, cu); link(o); o.location = (0, 0, z + depth / 2)
    if material: cu.materials.append(material)
    return o

def plate_mesh(name, hmap4, inside4, material):
    """The faceplate as a grid with one vertex per kit 2x pixel, displaced by the height map (mm)."""
    h2 = hmap4.reshape(M.PH, 2, M.PW, 2).mean((1, 3))
    hv = np.pad(h2, ((0, 1), (0, 1)), mode="edge")
    ins = np.pad(inside4.reshape(M.PH, 2, M.PW, 2).min((1, 3)), ((0, 1), (0, 1)), mode="constant") > 0.5
    ny, nx = hv.shape
    xs = (np.arange(nx) - M.PW / 2) / PX; ys = (M.PH / 2 - np.arange(ny)) / PX
    X, Y = np.meshgrid(xs, ys)
    V = np.stack([X, Y, hv], -1).reshape(-1, 3)
    idx = np.arange(nx * ny).reshape(ny, nx)
    q = np.stack([idx[:-1, :-1], idx[1:, :-1], idx[1:, 1:], idx[:-1, 1:]], -1).reshape(-1, 4)
    keep = ins.reshape(-1)[q].all(1); q = q[keep]
    uv = np.stack([np.repeat(np.arange(nx)[None], ny, 0) / (nx - 1), 1 - np.repeat(np.arange(ny)[:, None], nx, 1) / (ny - 1)], -1).reshape(-1, 2)
    return mesh_obj(name, V, q, material, True, uv)
