#!/usr/bin/env python3
"""Rewrites the "The controls" table of website/plugins/<Name>.json from the plugin's own parameters, read from the running
code (tools/screenshots: `shot_<Name> <dir> <Name> dumpparams > <dir>/<Name>.tsv`), so every row's name, range and help come from the same
parameter. (gen-manual-json.py matches names to help by position in the source, which slips when the table and the enum differ.)

  python3 tools/fix-manual-controls.py <dir with <Name>.tsv> Prism Vane ...      then: NODE_PATH=$(npm root -g) node website/build.mjs <Name>
"""
import json, os, re, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def load(tsv):
    ps = []
    for line in open(tsv, encoding='utf-8'):
        f = line.rstrip('\n').split('\t')
        if f[0] != 'P' or len(f) < 10: continue
        i, pid, name, lo, hi, unit, kind, ch, hp = int(f[1]), f[2], f[3], float(f[4]), float(f[5]), f[6], int(f[7]), f[8], f[9]
        ps.append(dict(i=i, id=pid, name=name, lo=lo, hi=hi, unit=unit, kind=kind, ch=ch, help=hp))
    return ps
def fmt(v): return str(int(v)) if abs(v - round(v)) < 1e-6 else ('%g' % round(v, 3))
def rng(p):
    if p['ch']: return p['ch']
    if p['hi'] - p['lo'] == 1 and not p['unit'] and p['lo'] == 0: return 'on / off' if p['kind'] else '0–1'
    return f"{fmt(p['lo'])}–{fmt(p['hi'])} {p['unit']}".strip()
def short(h):
    s = re.split(r'(?<=[.!?])\s+', h.strip())
    return ' '.join(s[:3])
NOTES = ('C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B')
def collapse(ps):
    """One row per control, in the window's order; a run of the same control for each line / node / pair / note is one row (Line 1 Level ... Line 16 Level -> Line 1-16 Level)."""
    def key(p):
        n = p['name']
        if n.startswith('Note ') and n[5:] in NOTES: return ('Note C to B',)
        m = re.sub(r'\d+', '#', n)
        return (m, p['help'])
    rows, seen = [], {}
    for p in ps:
        if not p['help']: continue
        k = key(p)
        if k in seen and k[0] != p['name']:
            seen[k][1] += 1; seen[k][2] = p; continue
        row = [p['name'], rng(p), short(p['help'])]
        seen[k] = [row, 1, p]
        rows.append((k, row))
    out = []
    for k, row in rows:
        r, cnt, last = seen[k]
        if cnt > 1:
            if k[0] == 'Note C to B': r[0] = 'Note C to B'
            else:
                a = re.findall(r'\d+', r[0]); b = re.findall(r'\d+', last['name'])
                nm = r[0]
                for x, y in zip(a, b): nm = nm.replace(x, f'{x}–{y}', 1) if x != y else nm
                r[0] = nm
        out.append(r)
    return out
if __name__ == '__main__':
    d, names = sys.argv[1], sys.argv[2:]
    for n in names:
        ps = load(os.path.join(d, n + '.tsv')); by = {p['name']: p for p in ps}
        path = f'{root}/website/plugins/{n}.json'; j = json.load(open(path, encoding='utf-8'))
        for s in j['sections']:
            if s['title'] == 'The controls':
                old = [r[0] for r in s['table']['rows']]
                s['table']['rows'] = collapse(ps)
                print(n, len(old), '->', len(s['table']['rows']), 'rows')
        json.dump(j, open(path, 'w', encoding='utf-8'), indent=1, ensure_ascii=False); open(path, 'a').write('\n')
