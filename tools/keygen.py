#!/usr/bin/env python3
"""Audio Summoner license key generator.

Makes a list of license keys to upload to Payhip (Product > License keys >
"Upload my own keys"). Needs Python 3 and:  pip install cryptography

    python keygen.py <product> <how many> <private key file> [first serial]

Products: warband, beastiary, siegecraft, haunt, incant, weathercaller, hearth, upmix,
          bundle (the six new plugins), everything (every paid plugin),
          voice, space, creatures, sounddesign, gameaudio, console (the themed bundles, see VERSIONS.md),
          visage, augur (and every other single plugin: see PRODUCTS below)

Example:  python keygen.py haunt 2000 audio_summoner_PRIVATE_signing_key.txt
          -> keys_haunt_1-2000.txt

KEEP THE PRIVATE KEY FILE SECRET. Never upload it to GitHub, Payhip or
anywhere else; anyone who has it can make keys for every plugin. Keep a
backup (e.g. a USB stick): without it you can't make new keys that the
plugins accept.
Use a different starting serial for each new batch of the same product
(the script tells you the next one), so keys are never duplicated.
"""
import base64, struct, sys
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

PRODUCTS = { 'warband': 1, 'beastiary': 2, 'siegecraft': 3, 'haunt': 4, 'incant': 5,
             'weathercaller': 6, 'hearth': 7, 'upmix': 8,
             'aether': 9,
             'apothecary': 10,
             'castbound': 11,
             'changeling': 12,
             'conflux': 13,
             'coven': 14,
             'exorcist': 15,
             'farcall': 16,
             'temper': 17,
             'goblingate': 18,
             'grindstone': 19,
             'hollow': 20,
             'leyline': 21,
             'lich': 22,
             'liturgy': 23,
             'loot': 24,
             'masonry': 25,
             'masquerade': 26,
             'matterize': 27,
             'mimic': 28,
             'ono': 29,
             'ouroboros': 30,
             'pan71': 31,
             'penrose': 32,
             'reaver': 33,
             'revenant': 34,
             'aeolus': 35,
             'sieve': 36,
             'sirlongbody': 37,
             'slumber': 38,
             'tongues': 39,
             'undercroft': 40,
             'vessel': 41,
             'leviathan': 42,
             'visage': 43,
             'augur': 44,
             'canopy': 45,
             'cataclysm': 46,
             'atlas': 47,
             'legion': 48,
             'portal': 49,
             'rift': 50,
             'shroom': 51,
             'fracture': 52,
             'dwindling': 53,
             'conflagration': 54,
             'prism': 55,
             'vane': 56,
             'chantry': 57,
             'reckoner': 58,
             'nimbus': 59,
             'anvil': 60,
             'bundle': 200, 'everything': 255,
             'voice': 201, 'space': 202, 'creatures': 203, 'sounddesign': 204,
             'gameaudio': 205, 'console': 206 }

def make_key (priv, product, serial):
    body = bytes ([product]) + serial.to_bytes (3, 'big')
    sig = priv.sign (b'AS1' + body)
    return 'AS-' + base64.urlsafe_b64encode (body + sig).decode().rstrip ('=')

def main():
    if len (sys.argv) < 4 or sys.argv[1] not in PRODUCTS:
        print (__doc__); sys.exit (1)
    name, count = sys.argv[1], int (sys.argv[2])
    first = int (sys.argv[4]) if len (sys.argv) > 4 else 1
    priv = Ed25519PrivateKey.from_private_bytes (bytes.fromhex (open (sys.argv[3]).read().strip()))
    last = first + count - 1
    assert last < (1 << 24), 'serials go up to 16777215'
    out = f'keys_{name}_{first}-{last}.txt'
    with open (out, 'w') as f:
        for s in range (first, last + 1):
            f.write (make_key (priv, PRODUCTS[name], s) + '\n')
    print (f'wrote {count} keys to {out}  (next batch: first serial {last + 1})')

if __name__ == '__main__':
    main()
