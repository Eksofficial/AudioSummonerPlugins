#!/usr/bin/env python3
"""Compare two sets of Vessel reference renders (t_render).
  compare_render.py GOLDEN NEW [--max-err-db -120]
GOLDEN / NEW are either two directories of .f32 files (error of each render against the golden, in dB relative to the golden's rms),
or two summary files (hash equal = identical; any other hash is a change, shown with its rms / peak change; --allow-rounding lets a hash that differs with rms and peak within 0.005 dB pass). Exit 1 on any difference above the limit.
Bit-identical renders always pass."""
import argparse, array, math, os, sys

def load(path):
    a = array.array('f'); 
    with open(path, 'rb') as f: a.frombytes(f.read())
    return a

def summary(path):
    d = {}
    for line in open(path):
        if line.startswith('#') or not line.strip(): continue
        n, lat, rms, pk, h = line.split()
        d[n] = (int(lat), float(rms), float(pk), h)
    return d

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('golden'); ap.add_argument('new'); ap.add_argument('--max-err-db', type=float, default=-120.0); ap.add_argument('--allow-rounding', action='store_true', help='summary mode: a changed hash with rms and peak within 0.005 dB passes (another compiler or flags)')
    a = ap.parse_args(); bad = 0; worst = -999.0; same = 0; rounding = 0
    if os.path.isdir(a.golden):
        names = sorted(f for f in os.listdir(a.golden) if f.endswith('.f32'))
        for f in names:
            g = load(os.path.join(a.golden, f)); p = os.path.join(a.new, f)
            if not os.path.exists(p): print('MISSING', f); bad += 1; continue
            n = load(p)
            if len(g) != len(n): print('LENGTH', f); bad += 1; continue
            if g == n: same += 1; continue
            se = sum((x - y) ** 2 for x, y in zip(g, n)); sg = sum(x * x for x in g)
            err = 10 * math.log10((se + 1e-30) / (sg + 1e-30)) if sg > 1e-12 else 10 * math.log10(se / len(g) + 1e-30)
            worst = max(worst, err)
            if err > a.max_err_db: print('DIFF %-44s %+.1f dB' % (f, err)); bad += 1
        print('%d renders: %d bit-identical, %d differ above %.0f dB, worst error %s dB' % (len(names), same, bad, a.max_err_db, '%.1f' % worst if worst > -999 else '-inf'))
    else:
        g, n = summary(a.golden), summary(a.new)
        for k in sorted(g):
            if k not in n: print('MISSING', k); bad += 1; continue
            if g[k][3] == n[k][3] and g[k][0] == n[k][0]: same += 1; continue
            # (--allow-rounding only) another compiler or flags can round floats differently: a changed hash with rms and peak within 0.005 dB is that, not a sound change
            # (decide real changes with the directory mode, which measures the error itself)
            if a.allow_rounding and g[k][0] == n[k][0] and abs(g[k][1] - n[k][1]) < 0.005 and abs(g[k][2] - n[k][2]) < 0.005: rounding += 1; continue
            print('DIFF %-44s lat %d->%d  rms %+.2f->%+.2f dB  peak %+.2f->%+.2f dB' % (k, g[k][0], n[k][0], g[k][1], n[k][1], g[k][2], n[k][2])); bad += 1
        print('%d renders: %d identical, %d equal to rounding, %d changed' % (len(g), same, rounding, bad))
    return 1 if bad else 0
sys.exit(main())
