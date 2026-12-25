# Moving toys for Cabal's ten effects, in the same style as toys.py (whose helpers and render step it reuses).
#   python3 -I fx.py <outdir> <frames> <scale> [name[:shard/of] ...]
import sys, os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'toys.py')).read()
exec(_src[:_src.index('# ---------------- the eleven')])

ACCENT.update(drive=0xe8682e, chorus=0xf08cb0, transient=0xd8b84a, eq=0x5ed8b4, compressor=0x5ea2e8,
              tapestop=0xe09a3c, delay=0x8ea4ff, grain=0x5cc484, afterimage=0xb884f0, reverb=0x8fd0f2)

def ball(at, rx, rz, m, ry=None, n=20):
    """an ellipsoid"""
    ry = rx if ry is None else ry; at = V(*at); v, f = [], []; K = 10
    for j in range(K + 1):
        a = -math.pi / 2 + math.pi * j / K; c = max(.001, math.cos(a))
        v += [at + V(rx * c * math.cos(TAU * i / n), ry * c * math.sin(TAU * i / n), rz * math.sin(a)) for i in range(n)]
    for j in range(K): f += [(j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i) for i in range(n)]
    f += [tuple(range(n))[::-1], tuple(range(K * n, (K + 1) * n))]
    return add(v, f, m, True)


def drive(M, u):
    d = bump(u, .15, .45, .62, .90)
    lathe([(.86, .02), (.80, .25), (.74, 1.05), (.58, 1.45), (.30, 1.70), (.001, 1.76)], M['iron'], 16, smooth=False)
    for z, r in ((.26, .81), (1.02, .75)): tube([V(r * math.cos(TAU * i / 48), r * math.sin(TAU * i / 48), z) for i in range(48)], .05, M['dark'], 8, True)
    tube([(.3, .35, 1.5), (.45, .45, 2.0)], .13, M['dark'], 12)
    box((0, -.78, .62), (.82, .12, .66), M['dark']); lathe([(.41, 0), (.41, .12)], M['dark'], 24, (0, -.72, .95), RX(math.radians(90)))
    for k, dx in enumerate((-.22, 0, .22)):
        h = (.20 + .55 * d) * (1.15 if k == 1 else .9) * (1 + .12 * math.sin(TAU * (u * 11 + k * .3)))
        flame((dx, -.86, .34), h, M['glow'], M['white'])
    box((0, -.90, .28), (.96, .18, .10), M['brass'])
    # the valve wheel
    c = V(1.18, -.55, .80); turn = d * TAU * 1.0
    tube([(.70, -.35, .80), c], .08, M['brass'])
    tube([c + V(.36 * math.cos(TAU * i / 32), 0, .36 * math.sin(TAU * i / 32)) for i in range(32)], .065, M['accent'], 10, True)
    for k in range(3):
        a = turn + TAU * k / 3
        tube([c, c + V(.34 * math.cos(a), 0, .34 * math.sin(a))], .04, M['accent'], 8)
    ball(c + V(0, -.08, 0), .09, .09, M['bone'])
    # the sound, squared off as the drive goes up
    pts = [V(-1.5 + 3.0 * i / 90, .2, 2.40 + .24 * clamp(math.sin(TAU * (i / 30 - u * 3)) * (1 + 4 * d), -1, 1)) for i in range(91)]
    noink(tube(pts, .042, M['glow'], 8))
    a = turn - .6
    return (c + V(.36 * math.cos(a), -.08, .36 * math.sin(a)), .12 <= u <= .92)


def chorus(M, u):
    d = bump(u, .12, .42, .66, .92)
    grab = None
    for k, x0 in enumerate((-1, 0, 1)):
        ph = TAU * (u * 4 + k / 3); sway = (.05 + .16 * d) * math.sin(ph) * (0 if k == 1 else 1) + (.05 * math.sin(ph) if k == 1 else 0)
        x = x0 * (.66 + .48 * d) + sway; y = .25 if k == 1 else -.12; z = .06 * max(0, math.sin(ph * 2)) + (.20 if k == 1 else 0)
        robe = M['accent'] if k == 1 else M['leather']
        if k == 1: lathe([(.46, 0), (.40, .22)], M['wood2'], 24, (x, y, 0))
        lathe([(.46, .02), (.34, .45), (.22, .92), (.10, 1.02)], robe, 10, (x, y, z), smooth=False)
        ball((x, y, z + 1.20), .25, .27, M['bone'])
        lathe([(.30, .98), (.34, 1.22), (.24, 1.50), (.001, 1.74)], robe, 12, (x, y + .15, z), smooth=False)
        for s in (-1, 1): ball((x + s * .09, y - .235, z + 1.24), .035, .045, M['dark'], .03, 10)
        op = .045 + .075 * max(0, math.sin(TAU * (u * 8 + k / 3)))
        ball((x, y - .235, z + 1.07), .06, op, M['dark'], .03, 12)
        f = (u * 4 + k / 3) % 1
        nx, nz = x + .22 + .12 * math.sin(f * 6), z + 1.70 + .65 * f
        if f < .9:
            ball((nx, y - .2, nz), .085, .062, M['glow'], .05, 12)
            noink(tube([(nx + .07, y - .2, nz), (nx + .07, y - .2, nz + .28), (nx + .17, y - .2, nz + .20)], .022, M['glow'], 6))
        if k == 2: grab = V(x + .30, y - .2, z + .62)
    return (grab, .10 <= u <= .94)


def transient(M, u):
    lathe([(.60, .02), (.52, .55), (.56, .62)], M['wood'], 14, smooth=False)
    box((-.05, 0, .74), (.80, .52, .24), M['iron']); box((-.05, 0, .96), (.46, .40, .22), M['iron'])
    box((0, 0, 1.19), (1.20, .56, .26), M['steel'])
    lathe([(.14, 0), (.09, .25), (.001, .60)], M['steel'], 14, (-.60, 0, 1.19), RY(math.radians(-90)))
    hits = ((.27, .30), (.72, 1.0))
    G = V(1.75, -.45, .85); C = V(.22, -.28, 1.50); dv = C - G; axis = dv.cross(V(0, 0, 1)).normalized()
    pull = .0
    for h, s in hits:
        q = u - h
        if -.20 <= q < -.04: pull = max(pull, s * sm((q + .20) / .16))
        elif -.04 <= q < 0: pull = max(pull, s * (1 - ((q + .04) / .04) ** 2))
        elif 0 <= q < .10: pull = max(pull, .14 * s * math.sin(math.pi * q / .10))
    R = Matrix.Rotation(.95 * pull, 3, axis); head = G + R @ dv
    tube([G, head], .065, M['wood'])
    box(head, (.30, .34, .46), M['dark'], (0, .95 * pull + .25, 0)); ball(head + R @ V(0, 0, .25), .10, .06, M['accent'])
    for h, s in hits:
        t = (u - h) % 1
        if t < .22:
            k = t / .22
            n = int(6 + 12 * s)
            for i in range(n):
                a = TAU * (i + .5) / n; r = (.25 + (.55 + 1.05 * s) * k) * (1 if i % 2 else .7)
                p = V(.0 + r * math.cos(a), -.35, 1.40 + r * math.sin(a) * .85)
                if p.z < .25: continue
                size = (.05 + .09 * s) * (1 - k)
                noink(lathe([(.001, -size * 2), (size, 0), (.001, size * 2)], M['glow'] if i % 3 else M['white'], 4, p, RY(math.pi / 2 - a), smooth=False))
    return (G.lerp(head, .18) + V(0, -.08, 0), True)


def eq(M, u):
    b = bump(u, .08, .24, .60, .76); c = bump(u, .40, .54, .80, .94)
    base = [.82, .92, .80, .86, .90, .98, .84, .72]
    wb = {1: .45, 2: 1.0, 3: .45}; wc = {4: .4, 5: 1.0, 6: .4}
    tops = []
    for i in range(8):
        x = -1.33 + .38 * i; y = -.18 if i % 2 else .14
        h = base[i] + .85 * b * wb.get(i, 0) - .62 * c * wc.get(i, 0)
        lathe([(.11, .02), (.075, h * .5), (.085, h)], M['bone'], 12, (x, y, 0))
        cap = M['accent'] if i % 2 == 0 else M['leather']
        lathe([(.001, h - .02), (.21, h - .02), (.20, h + .10), (.12, h + .21), (.001, h + .25)], cap, 16, (x, y, 0))
        for q, hh in ((-2.0, .11), (-.9, .08), (-1.45, .19)):
            rr = .20 if hh < .15 else .135
            ball((x + rr * math.cos(q), y + rr * math.sin(q), h + hh), .033, .033, M['white'], None, 8)
        tops.append(V(x, y, h + .42))
    pts = []
    P = [tops[0]] + tops + [tops[-1]]
    for i in range(1, len(P) - 2):
        for j in range(10):
            t = j / 10; p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]
            pts.append(.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    pts.append(tops[-1])
    noink(tube(pts, .030, M['glow'], 8))
    for p in tops: ball(p, .055, .055, M['white'], None, 10)
    g3, g6 = tops[2] + V(0, -.3, -.20), tops[5] + V(0, -.3, -.20)
    start = V(-1.7, -.8, .6)
    if u < .08: return path([(0, start, False), (.08, g3, True)], u)
    if u < .24: return (g3, True)
    if u < .40: return path([(.24, g3, False), (.40, g6, True)], u)
    if u < .54: return (g6, True)
    return path([(.54, g6, False), (.66, start, False), (1, start, False)], u)


def compressor(M, u):
    c = bump(u, .15, .45, .65, .92)
    lathe([(1.05, .02), (1.05, .18)], M['wood2'], 24)
    for x in (-1.05, 1.05): box((x, .1, 1.2), (.22, .32, 2.3), M['wood'])
    box((0, .1, 2.32), (2.45, .40, .24), M['wood2'])
    plate = 1.86 - .98 * c
    nat = .80 + .55 * abs(math.sin(math.pi * u * 8))          # the blob keeps jumping: the signal
    hgt = min(nat, plate - .18 - .02); R = .52 * math.sqrt(1.05 / hgt)
    ball((0, 0, .18 + hgt / 2), R, hgt / 2, M['accent'], R * .85, 28)
    ez = .18 + hgt * .60
    squint = hgt < .80
    for s in (-1, 1):
        fy = -R * .85 * .97
        if squint: noink(tube([(s * .30, fy, ez + .05), (s * .12, fy - .02, ez), (s * .30, fy, ez - .05)], .026, M['dark'], 6))
        else: ball((s * .19, fy + .02, ez), .065, .085, M['dark'], .05, 12)
    ball((0, -R * .85 * .98, ez - .17), .08 if not squint else .12, .05 if not squint else .025, M['dark'], .03, 12)
    lathe([(.80, plate), (.80, plate + .16)], M['iron'], 24)
    turn = c * TAU * 1.25
    tube([(0, 0, plate + .16), (0, 0, 2.54)], .09, M['steel'], 14)
    z = plate + .26
    while z < 2.18:
        tube([V(.11 * math.cos(TAU * i / 20), .11 * math.sin(TAU * i / 20), z + .10 * i / 20 ) for i in range(21)], .022, M['dark'], 6); z += .13
    a = turn - 2.2
    e = V(.62 * math.cos(a), .62 * math.sin(a), 2.54)
    tube([-e + V(0, 0, 5.08), e], .055, M['brass'])
    ball(e, .11, .11, M['bone']); ball(-e + V(0, 0, 5.08), .11, .11, M['bone'])
    return (e + V(0, -.08, 0), .12 <= u <= .94)


_SPEED = [1 - (1 - 0) * bump(i / 600, .22, .50, .64, .84) for i in range(601)]
_CUM = [0]
for _s in _SPEED[1:]: _CUM.append(_CUM[-1] + _s)

def tapestop(M, u):
    i = int(round(u * 600)); sp = _SPEED[i]; run = _CUM[i] / _CUM[-1]
    box((0, .25, .98), (2.85, .40, 1.86), M['wood']); box((0, .04, 1.00), (2.60, .06, 1.64), M['dark'])
    ang = -TAU * run * 7 / 3
    for x in (-.70, .70):
        c = V(x, -.10, 1.28)
        lathe([(.56, 0), (.56, .08)], M['steel'], 32, c, RX(math.radians(90)), smooth=False)
        lathe([(.42 if x < 0 else .34, 0), (.42 if x < 0 else .34, .02)], M['wax'], 32, c + V(0, -.085, 0), RX(math.radians(90)), smooth=False)
        for k in range(3):
            a = ang + TAU * k / 3
            ball(c + V(.26 * math.cos(a), -.12, .26 * math.sin(a)), .13, .13, M['dark'], .02, 14)
        ball(c + V(0, -.13, 0), .11, .11, M['accent'], .06, 14)
    sag = .26 * (1 - sp)
    tape = [(-1.12, -.16, 1.12), (-.95, -.16, .50), (-.40, -.18, .38 - sag * .5), (0, -.20, .36 - sag * .2), (.40, -.18, .38 - sag * .5), (.95, -.16, .55), (1.01, -.16, 1.10)]
    noink(tube(tape, .044, M['brass'], 8))
    box((0, -.14, .34), (.34, .16, .22), M['accent'])
    for x in (-.95, .95): ball((x, -.16, .50), .09, .09, M['iron'], .07, 12)
    # the pitch: a wave that stretches and goes flat as the tape slows
    ph = TAU * run * 12
    pts = [V(-1.45 + 2.9 * k / 120, .15, 2.40 + .22 * sp * math.sin((k / 120) * TAU * (.6 + 3.4 * sp) - ph)) for k in range(121)]
    noink(tube(pts, .040, M['glow'], 8))
    touch = V(1.20, -.35, 1.40); rest = V(1.85, -.7, .7)
    if u < .14: return (rest, False)
    if u < .22: return path([(.14, rest, False), (.22, touch, True)], u)
    if u < .64: return (touch, True)
    return path([(.64, touch, False), (.76, rest, False), (1, rest, False)], u)


def delay(M, u):
    far = bump(u, .34, .50, .90, .99)
    gap = .74 + .24 * far; step = .065 + .050 * far
    box((0, .2, 2.30), (3.5, .24, .18), M['wood2'])
    for x in (-1.72, 1.72): box((x, .2, 1.15), (.18, .26, 2.3), M['wood'], (0, -x * .03, 0))
    strikes = (.10, .60)
    xs = [-1.14 + gap * k * (1 - .05 * k) for k in range(4)]
    for k in range(4):
        s = .98 - .17 * k; x = xs[k]
        swing, t_ring = 0., None
        for h in strikes:
            hk = .10 + (h - .10) + k * (step if h > .3 else .065)
            t = (u - hk) % 1
            if t < .42:
                swing += .52 * (1 - .15 * k) * math.exp(-t * 7) * (1 - sm((t - .30) / .12)) * math.sin(TAU * t * 4.5)
                if t < .16: t_ring = t / .16
        P = V(x, .1, 2.2); R = RY(swing); drop = .50 + .07 * k
        def W(p): return P + R @ V(p[0] * s, p[1] * s, p[2] * s - drop)
        lathe([(.62 * s, -1.0 * s - drop), (.53 * s, -.91 * s - drop), (.41 * s, -.62 * s - drop), (.34 * s, -.20 * s - drop), (.30 * s, .10 * s - drop), (.19 * s, .28 * s - drop), (.001, .33 * s - drop)],
              M['accent'] if k == 0 else (M['steel'] if k % 2 else M['brass']), 28, P - R @ V(0, 0, 0), R)
        tube([P, W((0, 0, .30))], .035, M['iron'])
        tube([W((.53 * math.cos(TAU * i / 32), .53 * math.sin(TAU * i / 32), -.90)) for i in range(32)], .030, M['dark'], 6, True)
        ball(W((0, 0, -1.08)), .10 * s, .10 * s, M['glow'] if t_ring is not None else M['dark'], None, 10)
        if t_ring is not None:
            mid = V(x, -.25, 2.2 - drop - .5 * s)
            for a in (0, math.pi):
                wave(mid, (.55 + .35 * t_ring) * s + .05, M['glow'], .034 * (1 - t_ring) * (1 - .15 * k), a - .55, a + .55, RX(math.pi / 2))
    b0 = V(xs[0] - .45, -.45, .95); b3 = V(xs[3] + .12, -.45, .95)
    start = V(-1.9, -.9, .4)
    if u < .08: return path([(0, start, False), (.08, b0, True)], u)
    if u < .16: return (b0, True)
    if u < .34: return path([(.16, b0, False), (.34, b3, True)], u)
    if u < .52: return (b3, True)
    if u < .60: return path([(.52, b3, False), (.60, b0, True)], u)
    if u < .68: return (b0, True)
    return path([(.68, b0, False), (.85, start, False), (1, start, False)], u)


def grain(M, u):
    d = .28 + .72 * bump(u, .28, .46, .72, .90)
    lathe([(1.05, .02), (1.05, .30), (.98, .36)], M['base2'], 14, smooth=False)
    lathe([(.92, .40), (.92, .68), (.84, .74)], M['iron'], 14, smooth=False)
    ang = TAU * u * 3
    for k in range(5):
        a = ang + TAU * k / 5
        box((.62 * math.cos(a), .62 * math.sin(a), .745), (.40, .055, .03), M['dark'], (0, 0, a))
    lathe([(.14, .74), (.20, .98), (.52, 1.42), (.56, 1.50)], M['wood'], 14, smooth=False, cap=False)
    lathe([(.001, 1.30), (.40, 1.38), (.001, 1.58)], M['accent'], 14, smooth=False)
    for i in range(9):
        a = i * 2.4; r = .08 + .30 * ((i * .618) % 1)
        ball((r * math.cos(a), r * math.sin(a), 1.56 - .12 * r), .075, .06, M['accent'] if i % 3 else M['glow'], None, 8)
    h = V(.76 * math.cos(ang - 1.6), .76 * math.sin(ang - 1.6), .74)
    tube([h, h + V(0, 0, .62)], .065, M['wood2']); ball(h + V(0, 0, .70), .12, .12, M['bone'])
    for i in range(48):
        if (i * .618034) % 1 > d: continue
        f = (u * 6 + i * .381966) % 1; a = i * 2.39996
        r = .90 + .72 * f; z = .60 + .85 * f - 1.38 * f * f
        noink(box((r * math.cos(a), r * math.sin(a), max(.08, z)), (.085, .085, .085), M['glow'] if i % 4 else M['white'], (i + u * TAU * 4, i * .7, i)))
    return (h + V(0, -.08, .72), True)


def afterimage(M, u):
    c = V(0, .75, 1.35)
    tube([c + V(1.30 * math.cos(TAU * i / 64), 0, 1.22 * math.sin(TAU * i / 64)) for i in range(64)], .09, M['brass'], 10, True)
    for k in range(12):
        a = TAU * k / 12
        ball(c + V(1.42 * math.cos(a), 0, 1.34 * math.sin(a)), .06, .06, M['accent'], None, 10)
    box((0, .75, .10), (.9, .4, .14), M['wood2'])
    hold = .46 <= u < .76
    def pos(t): return V(1.05 * math.sin(TAU * t), -.25 + .15 * math.cos(TAU * t), 1.05 + .28 * math.sin(TAU * t * 2))
    def ghost(at, s, body, face):
        n = 24; prof = [(.40, -.45), (.36, -.20), (.34, .12), (.29, .33), (.17, .47), (.001, .52)]; v, f = [], []
        for j, (r, z) in enumerate(prof):
            for i in range(n):
                a = TAU * i / n; wav = (.10 * math.sin(a * 6 + u * TAU * 5) if j == 0 else 0)
                v.append(at + V(r * s * math.cos(a), r * s * math.sin(a) * .8, (z + wav) * s))
        for j in range(len(prof) - 1): f += [(j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i) for i in range(n)]
        add(v, f, body, True)
        if face:
            for q in (-1, 1): ball(at + V(q * .12 * s, -.29 * s, .14 * s), .05 * s, .07 * s, M['dark'], .03, 10)
            ball(at + V(0, -.31 * s, -.04 * s), .05 * s, .065 * s, M['dark'], .03, 10)
    shades = (0x9a6ed0, 0x76529f, 0x54396f)
    frozen = .46 if hold else u
    for k in (3, 2, 1):
        p = pos(frozen - .075 * k); p.y += .12 * k
        ghost(p, 1 - .13 * k, material(f'trail{k}', shades[k - 1]), True)
    g = pos(u)
    ghost(g, 1.0, M['bone'], True)
    btn = V(1.45, -.85, .12)
    lathe([(.22, 0), (.22, .10)], M['dark'], 16, btn)
    lathe([(.15, .10), (.15, .16 if hold else .24), (.001, .18 if hold else .28)], M['glow'] if hold else M['accent'], 16, btn)
    tip = btn + V(0, 0, .30)
    drag = g + V(.34, -.3, -.18)
    if u < .36: return (drag, True)
    if u < .46: return path([(.36, pos(.36) + V(.34, -.3, -.18), False), (.46, tip, True)], u)
    if u < .76: return (tip, True)
    if u < .90: return path([(.76, tip, False), (.90, pos(.90) + V(.34, -.3, -.18), True)], u)
    return (drag, True)


def reverb(M, u):
    size = bump(u, .34, .52, .86, .98)
    w = .98 + .55 * size
    box((0, .05, .04), (2 * w + .2, 1.5, .10), M['base2'])
    box((0, .78, .88), (2 * w, .16, 1.60), M['iron'])
    box((0, .68, .78), (.46, .04, .80), M['dark']); lathe([(.23, 0), (.23, .04)], M['dark'], 24, (0, .70, 1.18), RX(math.radians(90)))
    for x in (-w, w):
        box((x, .25, .92), (.20, 1.20, 1.70), M['steel'])
        box((x, -.36, .92), (.30, .10, 1.78), M['bone'])
        lathe([(.20, 0), (.001, .38)], M['accent'], 4, (x, .25, 1.77), smooth=False)
    apex = V(0, .70, 2.55)
    for x in (-w, w): tube([V(x, .70, 1.74), apex], .085, M['wood'])
    ball(apex, .12, .12, M['accent'])
    strikes = (.08, .58)
    swing = 0.
    for h in strikes:
        t = (u - h) % 1
        if t < .40: swing += .50 * math.exp(-t * 7) * (1 - sm((t - .28) / .12)) * math.sin(TAU * t * 4.5)
    P = V(0, .25, 2.05); R = RY(swing)
    tube([V(0, .70, 2.55), V(0, .25, 2.15)], .04, M['wood2']); tube([P + V(0, 0, .1), P], .03, M['iron'])
    lathe([(.30, -.62), (.25, -.55), (.19, -.36), (.16, -.14), (.10, -.03), (.001, 0)], M['brass'], 24, P - R @ V(0, 0, 0), R)
    ball(P + R @ V(0, 0, -.68), .07, .07, M['dark'])
    centre = V(0, -.05, 1.20)
    for h in strikes:
        t = (u - h) % 1
        if t > .46: continue
        for j in range(3):
            age = t - j * .055
            if age <= 0: continue
            r = .25 + age * 5.0; lim = w - .14
            # bounce between the walls
            m = r % (2 * lim); rr = m if m < lim else 2 * lim - m
            th = .034 * max(0, 1 - age / .42)
            for a in (0, math.pi):
                wave(centre, max(.12, rr), M['glow'] if r < lim else M['white'], th, a - .62, a + .62, RX(math.pi / 2))
    grab = V(w + .08, -.44, .95)
    rest = V(1.9, -.9, .4)
    if u < .24: return (rest, False)
    if u < .34: return path([(.24, rest, False), (.34, grab, True)], u)
    if u < .52: return (grab, True)
    if u < .60: return path([(.52, grab, False), (.60, rest, False)], u)
    if u < .80: return (rest, False)
    if u < .86: return path([(.80, rest, False), (.86, grab, True)], u)
    return (grab, True)


ALL = dict(drive=drive, chorus=chorus, transient=transient, eq=eq, compressor=compressor, tapestop=tapestop, delay=delay, grain=grain, afterimage=afterimage, reverb=reverb)

exec(_src[_src.index('def render(name, i):'):])
