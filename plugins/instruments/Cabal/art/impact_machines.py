#!/usr/bin/env python3
"""The living machines on the cards of Cabal's front window (ImpactView.cpp).

Each of the five drum machines (and Palisade's falling stones) is put together from its own sprite sheets the way its Editor
draws it, moved the way the Editor moves it (a little further, as the card is small), and saved as one row of frames:
    impact_<name>.png   FRAMES frames side by side: 0 at rest, 1 struck, then settling back
Run from anywhere:  python3 impact_machines.py [--sheet contact.png]     (needs Pillow and imagequant)
ImpactView.cpp reads the frame count as image width / frame width, frame width = width / FRAMES (kMachineFrames there).
"""
import math, os, re, sys
from PIL import Image, ImageDraw
import imagequant

HERE = os.path.dirname(os.path.abspath(__file__))
INSTR = os.path.abspath(os.path.join(HERE, "..", ".."))
FRAMES, DT = 12, 1.0 / 22.0          # ImpactView.cpp: kMachineFrames, kMachineFps
HIGH = 168                           # pixels a frame is high: twice the card picture
C30, COS, SIN = 0.8660254, 0.9743701, 0.2249511


class Machine:
    def __init__(self, folder, low):
        src = open(os.path.join(INSTR, folder, "Source", folder + "Sprites.h")).read()
        num = lambda k: float(re.search(r"\b%s = ([-\d.]+)f?" % k, src).group(1))
        self.px, self.w, self.h, self.cz = num("kPx"), int(num("kW")), int(num("kH")), num("kCz")
        self.sprites = {m[0]: tuple(int(v) for v in m[1:]) for m in re.findall(
            r'\{ "(\w+)", (\d+), (\d+), (\d+), (\d+), (\d+), (-?\d+), (-?\d+) \}', src)}
        self.sheets = {}
        self.folder, self.low = folder, low
        self.im = None

    def new(self):
        self.im = Image.new("RGBA", (self.w, self.h), (0, 0, 0, 0))

    def sprite(self, name):
        sheet, x, y, w, h, ox, oy = self.sprites[name]
        if sheet not in self.sheets:
            self.sheets[sheet] = Image.open(os.path.join(INSTR, self.folder, "Assets", "%s_%d.png" % (self.low, sheet))).convert("RGBA")
        return self.sheets[sheet].crop((x, y, x + w, y + h)), ox, oy

    def layer(self, pic, x, y):
        layer = Image.new("RGBA", self.im.size, (0, 0, 0, 0))
        layer.paste(pic, (int(round(x)), int(round(y))))
        self.im = Image.alpha_composite(self.im, layer)

    def put(self, name, dx=0.0, dy=0.0, stretch=None, turn=0.0):
        pic, ox, oy = self.sprite(name)
        x, y = ox + dx, oy + dy
        if stretch is not None:                      # (scale, about y0): the Deadfall spring
            k, y0 = stretch
            y, pic = y0 + (y - y0) * k, pic.resize((pic.width, max(1, int(round(pic.height * k)))), Image.LANCZOS)
        if turn:
            old = pic.size
            pic = pic.rotate(-math.degrees(turn), Image.BICUBIC, expand=True)
            x, y = x - (pic.width - old[0]) / 2, y - (pic.height - old[1]) / 2
        self.layer(pic, x, y)

    # world point -> offset for a sprite drawn "at" it, and -> a point on the whole picture
    def off(self, x, y, z, yaw=True):
        c, s = (COS, SIN) if yaw else (1.0, 0.0)
        return ((x * c - y * s) * self.px, -((x * s + y * c) * 0.5 + z * C30) * self.px)

    def at(self, x, y, z, yaw=True):
        d = self.off(x, y, z, yaw)
        return (self.w * 0.5 + d[0], self.h * 0.5 + d[1] + self.cz * self.px)

    def draw(self, fn):
        over = Image.new("RGBA", self.im.size, (0, 0, 0, 0))
        fn(ImageDraw.Draw(over))
        self.im = Image.alpha_composite(self.im, over)

    def sparks(self, p, age, n=7, colour=(255, 214, 140), reach=110.0, seed=1):
        if age < 0 or age >= 0.3:
            return
        u = age / 0.3

        def fn(d):
            for i in range(n):
                a = math.tau * ((i + 0.37 * seed) % n) / n + seed
                r = 16 + reach * (0.6 + 0.4 * ((i * 7 + seed) % 5) / 4) * u
                x, y = p[0] + math.cos(a) * r, p[1] + math.sin(a) * r * 0.6 + 60 * u * u
                t = 22 * (1 - u)
                d.line([(x, y), (x - math.cos(a) * t, y - math.sin(a) * t * 0.6)], fill=colour + (int(255 * (1 - u * 0.6)),), width=8)
        self.draw(fn)

    def ring(self, p, rx, age, colour=(255, 240, 210)):
        if 0 <= age < 0.22:
            u = age / 0.22
            r = rx * (0.25 + 0.95 * u)
            self.draw(lambda d: d.ellipse([p[0] - r, p[1] - r * 0.5, p[0] + r, p[1] + r * 0.5], outline=colour + (int(210 * (1 - u)),), width=7))


def spring_back(rest, k, damp, hold, t_hit, frame):
    """The Editors' hand: down (0) when it lands, held a moment, then thrown back to rest. Returns u at this frame."""
    t = frame * DT
    if frame == 0 or t < t_hit - 1e-6:
        return rest
    u, v, held, s = 0.0, 0.0, hold, t_hit
    while s < t - 1e-6:
        h = min(1.0 / 120, t - s)
        if held > 0:
            held -= h
        else:
            v += (rest - u) * k * h
            v *= math.exp(-h * damp)
            u = min(1.0, max(0.0, u + v * h))
        s += h
    return u


def age_of(frame, start):
    return -1.0 if frame == 0 else (frame - start) * DT


# ------------------------------------------------------------------ the machines
PLACE = [(-3.8215, -1.3543, 2.2494, 0.70, -0.4605, -0.4249, -0.8567, 0.2924), (-2.3594, -1.92, 2.3355, 0.79, -0.2779, -0.2624, -0.9196, 0.2924),
         (-0.6294, -2.2269, 2.4311, 0.89, -0.0733, -0.07, -0.9537, 0.2924), (1.3346, -2.1458, 2.5363, 1.0, 0.1558, 0.1484, -0.9447, 0.2924),
         (3.4409, -1.5316, 2.6511, 1.12, 0.4116, 0.3826, -0.8764, 0.2924)]
STRIKE = [3, 1, 2, 1, 2]             # the frame at which each shield is struck


def testudo(f, m):
    m.new()
    m.put("base")
    lift = 0.05 * math.sin(min(1.0, max(0.0, age_of(f, 1)) / 0.3) * math.pi) if f else 0.0
    n = max(1, min(10, int(round((1.0 - lift * 3) * 10))))
    m.put("prop_%02d" % n)
    m.put("rack")
    recs = []
    for i in range(4, -1, -1):
        x, y, z, r, turn, nx, ny, nz = PLACE[i]
        age = age_of(f, STRIKE[i])
        rec = math.exp(-age * 9) if age >= 0 else 0.0
        a = rec * 0.34 * abs(math.cos(age * 34)) if age >= 0 else 0.0
        dx = (-nx * a * COS + ny * a * SIN) * m.px
        dy = ((nx * SIN + ny * COS) * 0.5 + nz * C30) * a * m.px
        wall = [1, 0, 2, 0, 1][i]
        m.put("sh%d_%d" % (wall, i), dx, dy)
        recs.append((i, age))
    for i, age in recs:
        x, y, z = PLACE[i][:3]
        m.ring(m.at(x, y - 0.1, z), PLACE[i][3] * m.px, age)
    m.put("roof_%02d" % n)
    m.put("hinge")
    for i in range(4, -1, -1):
        x, y, z, r, turn = PLACE[i][:5]
        for j in (0, 2):
            d = (j - 1) * r * 0.62
            a, b = math.cos(turn) * d, math.sin(turn) * d
            u = spring_back(1.0, 170.0, 13.0, 0.05, STRIKE[i] * DT + (0.0 if j == 0 else DT), f)
            m.put("arm0_%d_%d" % (i, int(round(u * 7))), (a * COS - b * SIN) * m.px, -(a * SIN + b * COS) * 0.5 * m.px)
    for i, age in recs:
        x, y, z = PLACE[i][:3]
        m.sparks(m.at(x, y - 0.3, z), age, seed=i + 1)
    return m.im


def caltrop(f, m):
    m.new()
    m.put("base")
    m.put("wheelS")
    m.put("wheel_%d" % ((f * 2) % 9 if f else 0))
    m.put("postR")
    m.put("postL")
    a1, a2 = age_of(f, 1), age_of(f, 4)
    shaking = sum(math.exp(-a * 8) for a in (a1, a2) if a >= 0)
    dx = math.sin(f * 2.6) * shaking * 9
    m.put("under0", dx)
    for k, a in ((1, a1), (2, a2)):
        m.ring((m.w * 0.5, m.at(0, 0, 3.12)[1]), 2.0 * m.px, a)
    # the loose things on the skin jump when a stick lands
    for i in range(11):
        ang = i * 2.4 + 0.5
        rad = 0.35 + 1.25 * ((i * 5) % 11) / 10
        x, y = math.cos(ang) * rad, math.sin(ang) * rad
        start = 1 if x < 0 else 4
        t = age_of(f, start)
        z = max(0.0, math.sin(min(1.0, max(0.0, t) / (0.30 + 0.02 * (i % 4))) * math.pi)) * (0.55 + 0.1 * (i % 3)) if t >= 0 else 0.0
        o = m.off(x + dx / m.px, y, 3.12 + z, yaw=False)
        m.put("lz2_%d" % ((i + (f if z > 0.05 else 0)) % 4), o[0], o[1])
    h = 1.0 + (0.12 * math.exp(-a1 * 7) * math.sin(a1 * 30) if a1 >= 0 else 0.0)
    m.put("lid0", dx * 0.4, -h * C30 * m.px)
    m.put("arm_%02d" % max(0, min(16, int(round(h / 1.15 * 16)))))
    m.put("postF")
    for s, start, nm in ((0, 1, "L"), (1, 4, "R")):
        u = spring_back(0.6, 260.0, 14.0, 0.045, start * DT, f)
        m.put("stand" + nm)
        m.put("stick%s_%02d" % (nm, int(round(u * 12))))
    m.put("shB")
    for i in range(4):
        m.put("sh%d_%d" % (i, 2 if (f in (1, 2) and i == 1) or (f in (4, 5) and i == 2) else 0))
    for k, (x, a) in enumerate(((-1.2, a1), (1.2, a2))):
        m.sparks(m.at(x, -1.42, 3.25, yaw=False), a, n=9, seed=k + 2)
    return m.im


STAKE_X = [-3.85, -2.75, -1.65, -0.55, 0.55, 1.65, 2.75, 3.85]
TUNE = [44, 52, 62, 48, 72, 58, 82, 68]
MAT = [0, 0, 1, 1, 2, 2, 3, 3]
HEADS = [1, 4, 2, 6, 1, 3, 5, 2]     # the frame at which each head is struck (the stones: when one lands on it)


def stake(m, i, f, z, size):
    age = age_of(f, HEADS[i])
    rec = math.exp(-age * 9) if age >= 0 else 0.0
    zz = z - 0.42 * rec * abs(math.cos(age * 26)) if age >= 0 else z
    x = STAKE_X[i]
    o = m.off(x, 0.0, zz)
    d = (o[0], o[1])
    name = "st%d_%d" % (MAT[i], size)
    pic, ox, oy = m.sprite(name)
    cut = m.at(x, -0.78, 1.0)[1]
    top = oy + d[1]
    keep = int(round(cut - top))
    if keep > 0:
        m.layer(pic.crop((0, 0, pic.width, min(pic.height, keep))), ox + d[0], top)
    return d, age, m.at(x, 0.0, zz)


def palisade_frame(f, m, stones):
    m.new()
    m.put("base")
    heads = []
    for i in range(7, -1, -1):
        z = 2.75 + 2.0 * max(0.0, min(1.0, (TUNE[i] - 34) / 66))
        size = max(0, min(5, int(round(5.0 - (TUNE[i] - 42.0) * 0.1))))
        d, age, p = stake(m, i, f, z, size)
        heads.append((i, age, p, size))
        u = 1.0 if stones else spring_back(1.0, 190.0, 14.0, 0.05, HEADS[i] * DT, f)
        m.put("arm%d_%d" % (i % 3, int(round(u * 5))), d[0], d[1])
    m.put("front")
    m.put("basket")
    rad = [0.36, 0.404, 0.448, 0.492, 0.536, 0.58]
    for i, age, p, size in heads:
        m.ring(p, rad[size] * m.px * 1.3, age)
        m.sparks(p, age, n=5, seed=i + 1)
    return heads


def palisade(f, m):
    palisade_frame(f, m, False)
    return m.im


def stones(f, m):
    heads = palisade_frame(f, m, True)
    at = {i: p for i, _, p, _ in heads}
    # a stone lies on a head at rest; struck, they hop from head to head
    for k, (a, b, t0, t1) in enumerate(((0, 1, 0, 4), (2, 3, 1, 6), (4, 5, 0, 1), (5, 7, 1, 5), (7, 6, 5, 10), (1, 0, 4, 9))):
        if f == 0 and k in (1, 3, 4, 5):
            continue
        if f == 0:
            x, y = at[a]
        elif f < t0 or f > t1 + 2:
            continue
        else:
            u = min(1.0, (f - t0) / max(1, t1 - t0))
            x = at[a][0] + (at[b][0] - at[a][0]) * u
            y = at[a][1] + (at[b][1] - at[a][1]) * u - 4 * u * (1 - u) * 150
        pic, ox, oy = m.sprite("stone_%d" % ((f + k) % 6))
        pic = pic.resize((int(pic.width * 1.5), int(pic.height * 1.5)), Image.LANCZOS)
        m.layer(pic, x - pic.width / 2, y - pic.height * 0.75)
    return m.im


def springald(f, m):
    m.new()
    m.put("base")
    m.put("board2")
    m.put("bframe")
    B, SK, KARM = 2.54, (1.78, 0.15, 2.13), 1.92
    D = 0.88
    mix = lambda a, b, t: a + (b - a) * t
    #         0    1      2      3     4     5    6    7     8     9    10   11
    drawn = [D, 0.06, -0.12, 0.07, -0.03, 0.0, 0.0, 0.16, 0.36, 0.56, 0.74, D][f]
    claw = [D, D, D, 0.6, 0.3, 0.0, 0.0, 0.16, 0.36, 0.56, 0.74, D][f]
    recoil = [0, -0.26, -0.18, -0.06, 0.04, 0.02, 0, 0, 0, 0, 0, 0][f]
    swing = [0, 1, 0.8, 0.55, 0.35, 0.2, 0.1, 0, 0, 0, 0, 0][f]
    aim = 0.5

    def bow(q):
        a = mix(0.418879, -0.593412, q)
        x, y = SK[0] + KARM * math.cos(a), SK[1] + KARM * math.sin(a)
        x0 = SK[0] + KARM * math.cos(0.418879)
        hyp = math.hypot(x0, 0.32)
        return x, y, y - math.sqrt(max(0.0, hyp * hyp - x * x))

    zat = lambda y: SK[2] + (y - (-0.1)) * math.tan(aim * 0.261799)
    bx, by, bny = bow(drawn)
    cny = bow(claw)[2]
    zc = zat(cny)
    zn = SK[2] if 1 <= f <= 6 else zat(bny)
    # two bolts already in the cloth
    for i, (x, z) in enumerate(((-1.7, 4.4), (1.3, 5.6))):
        o = m.off(x, B - 0.82, z)
        m.put("bolt%d" % (i + 1), o[0], o[1])
    hit = m.at(0.1, B, 4.9)
    if f >= 4:
        o = m.off(0.1, B - 0.82, 4.9)
        m.put("bolt0", o[0], o[1], turn=0.2 * math.sin(f * 2.2) * math.exp(-(f - 4) * 0.45))
    kick = m.off(0.0, recoil, 0.0)

    def strings(front):
        if (mix(bny, by, 1.0 / bx) < SK[1]) != front:
            return

        def fn(d):
            for k in range(4):
                dz = (k - 1.5) * 0.17
                p0, p1 = m.at(-bx, by, SK[2] + dz), m.at(bx, by, SK[2] + dz)
                mid = m.at(0.0, bny, zn + dz)
                o = swing * 24 * math.sin(f * (2.1 + 0.4 * k) + k)
                pts = [(p0[0] + kick[0], p0[1] + kick[1]), (mid[0] + kick[0], mid[1] + kick[1] + o), (p1[0] + kick[0], p1[1] + kick[1])]
                d.line(pts, fill=(20, 12, 24, 230), width=9, joint="curve")
                d.line(pts, fill=(240, 217, 160, 255), width=5, joint="curve")
        m.draw(fn)

    put = lambda name, *a: m.put(name, kick[0], kick[1])
    put("rods")
    o = m.off(0.0, 1.37, 0.0)
    m.put("bar", o[0], o[1])
    strings(False)
    for n in ("wheelsR", "cart", "wheelsL", "bowB"):
        put(n)
    put("stock_%d" % int(round(aim * 6)))
    put("bowR")
    arm = "%02d" % max(0, min(10, int(round(drawn * 10))))
    for s in "LR":
        put("arm%s_%s" % (s, arm))
        put("sk%s_3" % s)
    put("bowP")
    if not 1 <= f <= 6:
        o = m.off(0.0, cny + 0.1, zc - 0.1)
        m.put("bolt0", o[0] + kick[0], o[1] + kick[1])

    def rope(d):
        a, b = m.at(0.0, cny - 0.3, zc), m.at(0.0, -2.72, 1.94)
        d.line([(a[0] + kick[0], a[1] + kick[1]), (b[0] + kick[0], b[1] + kick[1])], fill=(30, 18, 28, 230), width=9)
        d.line([(a[0] + kick[0], a[1] + kick[1]), (b[0] + kick[0], b[1] + kick[1])], fill=(216, 184, 134, 255), width=5)
    m.draw(rope)
    strings(True)
    o = m.off(0.0, cny, zc)
    m.put("nut", o[0] + kick[0], o[1] + kick[1])
    for n in ("bowT", "capL_3", "capR_3", "cheek"):
        put(n)
    put("wl_%d" % (f % 6 if f >= 6 and f < 11 else 0))
    if 1 <= f <= 3:                                    # the bolt in the air
        u = f / 4.0
        x, y, z = 0.1 * u, mix(cny + 0.4, B - 0.82, u), mix(zc, 4.9, u) + 4 * u * (1 - u) * 0.5
        o = m.off(x, y, z)
        m.put("bolt0", o[0], o[1])
        a, b = m.at(x, y - 0.55, z - 0.5), m.at(x, y - 0.1, z - 0.1)
        m.draw(lambda d: d.line([a, b], fill=(255, 236, 200, 150), width=10))
    m.ring(hit, 1.0 * m.px, age_of(f, 4))
    m.sparks(hit, age_of(f, 4), n=8, seed=3)
    return m.im


def deadfall(f, m):
    m.new()
    m.put("base")
    m.put("frameB")
    LOW, FOOT, TOP, REST, MAG = 1.92, 2.79, 4.49, 2.58, 7.25
    floor = LOW + (FOOT - LOW) * 0.25
    age = age_of(f, 1)
    z = 0.0
    if age >= 0:                                       # struck: down onto the floor, up on the spring, and settling
        z = -0.75 * math.exp(-age * 5.0) * math.sin((age + 0.03) * 19.0)
        z = max(floor - FOOT, z)
    m.put("ringB_00")
    m.put("slab0_%02d" % int(round(max(0.0, min(1.0, (floor - LOW) / (FOOT - LOW))) * 8)))
    m.ring(m.at(0, 0, floor + 0.05, yaw=False), 1.9 * m.px, age_of(f, 2))
    dy = -z * C30 * m.px
    m.put("weight0", 0, dy)
    length = max(0.3, min(4.3, REST - z))
    n = int(round((length - 0.3) / 4.0 * 36))
    sl = 0.3 + 4.0 * n / 36.0
    m.put("spring_%02d" % n, stretch=(length / sl, m.at(0, 0, MAG - 0.09, yaw=False)[1]))
    m.put("cupF", 0, dy)
    m.put("crown")
    m.put("ringF_00")
    m.put("brakeL")
    m.put("brakeR")
    ham = 7.0
    if f:                                              # the hammer lands on frame 1 and is thrown back
        ham, v, s = 0.0, 60.0, DT
        while s < f * DT - 1e-6:
            v += (7.0 - ham) * 420.0 / 240
            v *= math.exp(-13.0 / 240)
            ham = max(0.0, min(18.0, ham + v / 240))
            s += 1.0 / 240
    m.put("hammer_%02d" % int(round(ham)))
    m.put("frameF")
    m.sparks(m.at(-0.75, 0.0, 3.4, yaw=False), age, n=10, seed=2)
    m.sparks(m.at(0.0, -0.4, floor + 0.1, yaw=False), age_of(f, 2), n=8, colour=(226, 206, 180), reach=130, seed=5)
    keys = [(int(k[3:5]), k) for k in m.sprites if re.match(r"key\d\d_0$", k)]
    angle = [-80.5, -69, -57.5, -46, -34.5, -11.5, 0, 11.5, 23, 34.5, 46, 57.5, 80.5]
    for note, name in sorted(keys, key=lambda p: -abs(angle[p[0]])):
        m.put("key%02d_%d" % (note, 2 if f in (1, 2) and note == 4 else 0))
    return m.im


# (name, folder, sheet prefix, frames, share of the machine's height cut from the bottom)
ALL = [("testudo", "Testudo", "testudo", testudo, 0.03), ("caltrop", "Caltrop", "caltrop", caltrop, 0.14), ("palisade", "Palisade", "palisade", palisade, 0.06),
       ("stones", "Palisade", "palisade", stones, 0.06), ("springald", "Springald", "springald", springald, 0.08), ("deadfall", "Deadfall", "deadfall", deadfall, 0.10)]


def main():
    rows, total = [], 0
    for name, folder, low, fn, cut in ALL:
        m = Machine(folder, low)
        frames = [fn(f, m).copy() for f in range(FRAMES)]
        # one box for every frame, from the machine at rest and in motion
        boxes = [f.getchannel("A").point(lambda a: 255 if a > 24 else 0).getbbox() for f in frames]
        x0, y0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
        x1, y1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
        y1 = int(y1 - (y1 - y0) * cut)
        wide = int(round((x1 - x0) * HIGH / (y1 - y0)))
        strip = Image.new("RGBA", (wide * FRAMES, HIGH), (0, 0, 0, 0))
        for i, f in enumerate(frames):
            small = f.crop((x0, y0, x1, y1)).convert("RGBa").resize((wide, HIGH), Image.LANCZOS).convert("RGBA")
            strip.paste(small, (i * wide, 0))
        out = os.path.join(HERE, "impact_%s.png" % name)
        imagequant.quantize_pil_image(strip, dithering_level=0.0, max_colors=256).save(out, optimize=True)
        size = os.path.getsize(out)
        total += size
        print("%-10s %d x %d  frame %d  %6d bytes" % (name, strip.width, strip.height, wide, size))
        rows.append((name, out, wide))
    print("total", total)
    if "--sheet" in sys.argv:                          # every frame of every machine on the card's dark inset, for looking at
        per = 6
        cell = max(w for _, _, w in rows)
        sheet = Image.new("RGBA", (cell * per, HIGH * 2 * len(rows)), (22, 18, 30, 255))
        d = ImageDraw.Draw(sheet)
        for r, (name, out, wide) in enumerate(rows):
            strip = Image.open(out).convert("RGBA")
            for i in range(FRAMES):
                x, y = (i % per) * cell, r * 2 * HIGH + (i // per) * HIGH
                sheet.alpha_composite(strip.crop((i * wide, 0, (i + 1) * wide, HIGH)), (x, y))
                d.text((x + 4, y + 4), "%s %d" % (name, i), fill=(200, 200, 210, 255))
        sheet.convert("RGB").save(sys.argv[sys.argv.index("--sheet") + 1])


if __name__ == "__main__":
    main()
