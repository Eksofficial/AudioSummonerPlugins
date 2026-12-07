#!/usr/bin/env python3
"""Packs built VST3s into one zip per plugin (the .vst3, the manual PDF and the README), then one zip of all of them.

  python3 tools/package-release.py <folder with .vst3 bundles, searched recursively> <output folder> [--all] [--bundles]

Each zip is <Name>-v<version>-Windows.zip; the version is read from the build itself (Contents/Resources/
moduleinfo.json), and a warning is printed if it differs from plugins/*/<Name>/VERSION. The manual and README come from
website/out/<Name>/ (make them with tools/gen-manual-json.py and website/build.mjs). --all also writes
AudioSummoner-All.zip with every plugin zip found in the output folder (so run it last, or again after more groups).
--bundles writes one Bundle-<Name>-Windows.zip per themed bundle (the plugin zips inside; a plugin with no zip yet is
left out and reported), for the Payhip bundle products. Keep BUNDLES in step with SkLicense.h and VERSIONS.md.
"""
BUNDLES = {
 'Voice': ['Aether', 'Exorcist', 'Masquerade', 'Leyline', 'Changeling'],
 'Space': ['Hollow', 'Masonry', 'Pan71', 'Farcall', 'Revenant'],
 'Creatures': ['Beastiary', 'Lich', 'Reaver'],
 'SoundDesign': ['Temper', 'Grindstone', 'Slumber', 'Vessel', 'Sieve', 'Conflux'],
 'Console': ['Temper', 'Prism', 'Vane', 'Chantry', 'Reckoner', 'Nimbus', 'Anvil'],
 'GameAudioExtras': ['Coven', 'Castbound', 'Liturgy', 'Loot', 'GoblinGate', 'Mimic', 'SirLongbody'],
}
import os, sys, re, json, glob, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def norm(s): return re.sub(r'[^a-z0-9]', '', s.lower())

def plugin_dirs():
    return {norm(os.path.basename(p)): p for p in glob.glob(f'{root}/plugins/*/*') if os.path.exists(p + '/plugin.cmake')}

def add_tree(z, src, arc):
    for dp, dn, fn in os.walk(src):
        for f in fn:
            full = os.path.join(dp, f)
            z.write(full, os.path.join(arc, os.path.relpath(full, src)))

def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) < 2: print(__doc__); sys.exit(1)
    src, out = args
    os.makedirs(out, exist_ok=True)
    dirs = plugin_dirs()
    if '--bundles' in sys.argv:
        for b, names in BUNDLES.items():
            have, lack = [], []
            for n in names:
                f = sorted(glob.glob(os.path.join(out, f'{n}-v*-Windows.zip')))
                (have if f else lack).append(f[-1] if f else n)
            zp = os.path.join(out, f'Bundle-{b}-Windows.zip')
            with zipfile.ZipFile(zp, 'w', zipfile.ZIP_STORED) as z:
                for f in have: z.write(f, os.path.basename(f))
            print(f'{b:16s} {len(have)} of {len(names)} plugins, {os.path.getsize(zp)/1e6:5.0f} MB' + (f'   LEFT OUT (no zip yet): {lack}' if lack else ''))
    elif '--all' not in sys.argv:
        for dp, dn, fn in os.walk(src):
            for d in list(dn):
                if d.endswith('.vst3'):
                    dn.remove(d)
                    bundle = os.path.join(dp, d)
                    name = os.path.basename(dirs.get(norm(d[:-5]), d[:-5]))
                    pd = dirs.get(norm(d[:-5]))
                    ver = '?'
                    mi = os.path.join(bundle, 'Contents', 'Resources', 'moduleinfo.json')
                    if os.path.exists(mi):
                        m = re.search(r'"Version"\s*:\s*"([^"]+)"', open(mi, encoding='utf-8').read())
                        if m: ver = m.group(1)
                    want = open(pd + '/VERSION').read().strip() if pd else None
                    note = '' if want in (None, ver) else f'   (repo VERSION is {want}: rebuild?)'
                    web = f'{root}/website/out/{name}'
                    docs = [f for f in (f'{web}/{name}_Manual.pdf', f'{web}/README.md') if os.path.exists(f)]
                    missing = [x for x in ('_Manual.pdf', 'README.md') if not any(f.endswith(x) for f in docs)]
                    zp = os.path.join(out, f'{name}-v{ver}-Windows.zip')
                    for old in glob.glob(os.path.join(out, f'{name}-v*-Windows.zip')):
                        if old != zp: os.remove(old)
                    with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
                        add_tree(z, bundle, d)
                        for f in docs: z.write(f, os.path.basename(f))
                    print(f'{name:14s} v{ver:8s} {os.path.getsize(zp)/1e6:6.1f} MB' + (f'  MISSING {missing}' if missing else '') + note)
    else:
        zs = sorted(glob.glob(os.path.join(out, '*-Windows.zip')))
        zp = os.path.join(out, 'AudioSummoner-All.zip')
        with zipfile.ZipFile(zp, 'w', zipfile.ZIP_STORED) as z:
            for f in zs: z.write(f, os.path.basename(f))
        print(f'{len(zs)} plugin zips -> {zp} ({os.path.getsize(zp)/1e6:.0f} MB)')

if __name__ == '__main__':
    main()
