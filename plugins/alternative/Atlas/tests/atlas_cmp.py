#!/usr/bin/env python3
# Compares two atlas_dump directories scene by scene: identical, or the largest difference in dB below the loudest sample of the scene.
import sys, os, struct, math
import array
a, b = sys.argv[1], sys.argv[2]
limit = int(sys.argv[3]) if len(sys.argv) > 3 else 10**9
ident = 0; rows = []
for fn in sorted(os.listdir(a))[:limit]:
    if not fn.endswith('.f32') or not os.path.exists(os.path.join(b, fn)): continue
    x = array.array('f'); y = array.array('f')
    x.frombytes(open(os.path.join(a, fn), 'rb').read()); y.frombytes(open(os.path.join(b, fn), 'rb').read())
    if x == y: ident += 1; continue
    n = min(len(x), len(y)); pk = max(abs(v) for v in x) + 1e-30; md = max(abs(x[i] - y[i]) for i in range(n))
    rows.append((fn, 20 * math.log10(md / pk + 1e-30)))
print('identical: %d' % ident)
for fn, db in rows: print('%s differs: max %.1f dB below the scene peak' % (fn, db))
if rows: print('worst: %.1f dB' % max(r[1] for r in rows))
