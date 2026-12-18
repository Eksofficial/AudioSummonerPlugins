#!/usr/bin/env python3
"""Packs built VST3s into one zip per plugin (the .vst3, the manual PDF and the README), then one zip of all of them.

  python3 tools/package-release.py <folder with .vst3 bundles, searched recursively> <output folder> [--all] [--bundles]

Each zip is <Name>-v<version>-Windows.zip; the version is read from the build itself (Contents/Resources/
moduleinfo.json), and a warning is printed if it differs from plugins/*/<Name>/VERSION. The manual and README come from
website/out/<Name>/ (make them with tools/gen-manual-json.py and website/build.mjs). --all also writes
AudioSummoner-All.zip with every plugin zip found in the output folder (so run it last, or again after more groups).
--bundles writes one Bundle-<Name>-Windows.zip per themed bundle (the plugin zips inside; a plugin with no zip yet is
left out and reported), for the bundle download. Keep BUNDLES in step with SkLicense.h and VERSIONS.md.

  python3 tools/package-release.py --add-mac <Mac download from Build All: its zip or the unzipped folder> <folder with the zips> [--no-mac-note]

--add-mac puts each plugin's Mac build beside its Windows one: from <Name>-v<version>-Windows.zip it writes
<Name>-v<version>.zip with Windows/<Name>.vst3, macOS/<Name>.vst3 and the manual and README at the top. The Windows
zip is left as it is. The Mac build is taken from <Name>-VST3-macOS.zip (Build All's macOS job; found at any depth,
also inside zips) and copied entry by entry, so its file modes and signature stay as built. A plugin whose Mac build
is missing or has another version keeps only its Windows zip (reported). Each combined zip also gets
"macOS - read me first.txt" (unsigned beta, where to put it, how to open it); --no-mac-note leaves it out. --all and --bundles use the combined zip where there is one.
"""
BUNDLES = {
 'Console': ['Prism', 'Vane', 'Chantry', 'Reckoner', 'Nimbus', 'Anvil'],
 'Console2': ['Temper', 'Warden', 'Vault', 'Fray', 'Thud'],
}
import os, sys, re, json, glob, io, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def norm(s): return re.sub(r'[^a-z0-9]', '', s.lower())

def plugin_dirs():
    return {norm(os.path.basename(p)): p for p in glob.glob(f'{root}/plugins/*/*') if os.path.exists(p + '/plugin.cmake')}

def add_tree(z, src, arc):
    for dp, dn, fn in os.walk(src):
        for f in fn:
            full = os.path.join(dp, f)
            z.write(full, os.path.join(arc, os.path.relpath(full, src)))

MAC_NOTE = """{name} for macOS (beta)

This Mac build is a beta. It is a VST3 plug-in for Apple silicon Macs (M1 and later; not Intel). There is no Audio Unit
version yet, so Logic Pro and GarageBand cannot load it; use a host that loads VST3 (Ableton Live, Reaper,
Cubase, Bitwig, Studio One and others).

It is not signed with an Apple Developer ID or notarized by Apple, so macOS may refuse to open it at first.

1. Copy macOS/{name}.vst3 into  ~/Library/Audio/Plug-Ins/VST3  (or /Library/Audio/Plug-Ins/VST3 for every user).
2. If your host skips it, or macOS says it cannot be opened or is damaged, open Terminal and run:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/{name}.vst3
   then rescan plug-ins in your host.

Problems on a Mac help the beta: tell us what host and macOS version you use.
"""

def mac_builds(path):
    """{normalised plugin name: (bytes of <Name>-VST3-macOS.zip, where it was found)} from a folder or zip, any depth."""
    found = {}
    def from_zip(data, where):
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for n in z.namelist():
                b = os.path.basename(n)
                if b.endswith('-VST3-macOS.zip'): found[norm(b[:-len('-VST3-macOS.zip')])] = (z.read(n), f'{where}/{n}')
                elif b.lower().endswith('.zip'): from_zip(z.read(n), f'{where}/{n}')
    if os.path.isdir(path):
        for dp, dn, fn in os.walk(path):
            for f in fn:
                full = os.path.join(dp, f)
                if f.endswith('-VST3-macOS.zip'): found[norm(f[:-len('-VST3-macOS.zip')])] = (open(full, 'rb').read(), full)
                elif f.lower().endswith('.zip'): from_zip(open(full, 'rb').read(), full)
    else:
        from_zip(open(path, 'rb').read(), path)
    return found

def add_mac(mac_path, out, note):
    macs = mac_builds(mac_path)
    print(f'{len(macs)} Mac builds found')
    done, skipped = 0, []
    for wz in sorted(glob.glob(os.path.join(out, '*-v*-Windows.zip'))):
        m = re.match(r'^(.+?)-v(\d+(?:\.\d+)*)-Windows\.zip$', os.path.basename(wz))
        if not m: continue
        name, ver = m.groups()
        mac = macs.get(norm(name))
        if not mac: skipped.append(f'{name}: no Mac build'); continue
        mz = zipfile.ZipFile(io.BytesIO(mac[0]))
        top = sorted({n.split('/')[0] for n in mz.namelist() if n.split('/')[0].endswith('.vst3')})
        if len(top) != 1: skipped.append(f'{name}: Mac zip holds {top or "no .vst3"}'); continue
        mi = [n for n in mz.namelist() if n.endswith('Contents/Resources/moduleinfo.json')]
        mver = None
        if mi:
            vm = re.search(r'"Version"\s*:\s*"([^"]+)"', mz.read(mi[0]).decode('utf-8', 'replace'))
            mver = vm and vm.group(1)
        if not mver:   # no moduleinfo.json: take the version from the download's name, <Name>-v<version>-VST3-macOS
            vm = re.search(r'-v(\d+(?:\.\d+)*)-VST3-macOS', mac[1])
            mver = vm and vm.group(1)
        if mver != ver: skipped.append(f'{name}: Windows v{ver}, Mac v{mver}'); continue
        zp = os.path.join(out, f'{name}-v{ver}.zip')
        with zipfile.ZipFile(wz) as w, zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for i in w.infolist():
                arc = ('Windows/' + i.filename) if i.filename.split('/')[0].endswith('.vst3') else i.filename
                c = zipfile.ZipInfo(arc, i.date_time); c.external_attr, c.create_system, c.compress_type = i.external_attr, i.create_system, zipfile.ZIP_DEFLATED
                z.writestr(c, w.read(i), compresslevel=9)
            for i in mz.infolist():
                c = zipfile.ZipInfo('macOS/' + i.filename, i.date_time); c.external_attr, c.create_system, c.compress_type = i.external_attr, i.create_system, zipfile.ZIP_DEFLATED
                z.writestr(c, mz.read(i), compresslevel=9)
            if note:
                c = zipfile.ZipInfo('macOS - read me first.txt', (2026, 1, 1, 0, 0, 0)); c.external_attr = 0o644 << 16; c.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(c, MAC_NOTE.format(name=top[0][:-5]))
        done += 1
        print(f'{name:16s} v{ver:8s} {os.path.getsize(zp)/1e6:6.1f} MB  -> {os.path.basename(zp)}')
    print(f'{done} combined zips written' + (f'; Windows only: {len(skipped)}' if skipped else ''))
    for s_ in skipped: print('  ' + s_)

def newest_zip(out, n):
    """The plugin's combined zip if there is one, else its Windows zip (newest version), else None."""
    def ver(f): return [int(x) for x in re.search(r'-v(\d+(?:\.\d+)*)', os.path.basename(f)).group(1).split('.')]
    fs = [f for f in glob.glob(os.path.join(out, f'{n}-v*.zip')) if re.match(rf'^{re.escape(n)}-v\d+(?:\.\d+)*(-Windows)?\.zip$', os.path.basename(f))]
    fs.sort(key=lambda f: (ver(f), not f.endswith('-Windows.zip')))
    return fs[-1] if fs else None

def main():
    if '--add-mac' in sys.argv:
        args = [a for a in sys.argv[1:] if not a.startswith('--')]
        if len(args) < 2: print(__doc__); sys.exit(1)
        add_mac(args[0], args[1], '--no-mac-note' not in sys.argv); return
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) < 2: print(__doc__); sys.exit(1)
    src, out = args
    os.makedirs(out, exist_ok=True)
    dirs = plugin_dirs()
    if '--bundles' in sys.argv:
        for b, names in BUNDLES.items():
            have, lack = [], []
            for n in names:
                f = newest_zip(out, n)
                (have if f else lack).append(f or n)
            zp = os.path.join(out, f'Bundle-{b}.zip' if any(not f.endswith('-Windows.zip') for f in have) else f'Bundle-{b}-Windows.zip')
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
        names = sorted({re.match(r'^(.+?)-v\d', os.path.basename(f)).group(1) for f in glob.glob(os.path.join(out, '*-v*.zip')) if re.match(r'^.+?-v\d+(?:\.\d+)*(-Windows)?\.zip$', os.path.basename(f))})
        zs = [newest_zip(out, n) for n in names]
        zp = os.path.join(out, 'AudioSummoner-All.zip')
        with zipfile.ZipFile(zp, 'w', zipfile.ZIP_STORED) as z:
            for f in zs: z.write(f, os.path.basename(f))
        print(f'{len(zs)} plugin zips -> {zp} ({os.path.getsize(zp)/1e6:.0f} MB)')

if __name__ == '__main__':
    main()
