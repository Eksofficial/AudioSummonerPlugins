#!/usr/bin/env python3
"""Makes licence keys for every product in one go (default 2000 each).

    python keygen_all.py <private key file> [how many, default 2000] [first serial, default 1]

Writes one file per product into a folder "keys_out" next to where you run it
(keys_aether_1-2000.txt ...), ready to upload to Payhip. Needs keygen.py in the
same folder and:  pip install cryptography

It never overwrites a file that exists, so running it twice is harmless. For a
second batch of keys later, give a new first serial (the script prints the next one).

Products made: every paid plugin, the themed bundles and Everything. Not made:
the retired plugins, Warband and Siegecraft (not priced yet); add their names to
EXTRA below if you want them.
KEEP THE PRIVATE KEY FILE SECRET: do not put it in the repo or upload it.
"""
import os, sys
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
import keygen

SKIP = {'warband', 'siegecraft', 'haunt', 'incant', 'weathercaller', 'hearth', 'bundle'}   # retired, unpriced, or the old six-pack
EXTRA = []   # e.g. ['warband', 'siegecraft']

def main():
    if len(sys.argv) < 2:
        print(__doc__); sys.exit(1)
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 2000
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    last = first + count - 1
    assert last < (1 << 24), 'serials go up to 16777215'
    priv = Ed25519PrivateKey.from_private_bytes(bytes.fromhex(open(sys.argv[1]).read().strip()))
    os.makedirs('keys_out', exist_ok=True)
    names = [n for n in keygen.PRODUCTS if n not in SKIP or n in EXTRA]
    made = 0
    for name in names:
        out = os.path.join('keys_out', f'keys_{name}_{first}-{last}.txt')
        if os.path.exists(out):
            print(f'skipped {name}: {out} exists'); continue
        with open(out, 'w') as f:
            for s in range(first, last + 1):
                f.write(keygen.make_key(priv, keygen.PRODUCTS[name], s) + '\n')
        made += 1
        print(f'{name:14s} {count} keys -> {out}')
    print(f'done: {made} files in keys_out (next batch: first serial {last + 1})')

if __name__ == '__main__':
    main()
