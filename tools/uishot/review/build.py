#!/usr/bin/env python3
"""Builds the UI review page: renders (PNG from tools/uishot) + notes.json + template.html -> out/index.html and out/img/*.webp.
usage: build.py <renders_dir> <out_dir>
"""
import json, os, re, sys, glob, datetime
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
renders, out = sys.argv[1], sys.argv[2]
os.makedirs(out + '/img', exist_ok=True)

FAMILY = {}
for fam, names in {
  'kit': 'Beastiary Siegecraft Castbound Gauntlet Leviathan Lich Loot Portal Descent Legion Harbinger Liturgy Haunt Hearth Incant Inferno Weathercaller',
  'rite': 'Conflux Vessel Changeling Congregation Corruption Farcall Grindstone Ono Ouroboros Penrose Plate Quarrel Undercroft Tongues Distance',
  'cantrip': 'Behemoth Bonecrawl Bramble Gnomicide GoblinGate Mimic Sieve SirLongbody Sporedom Wayfarer Alembic ItsComing Polymorph',
  'own': 'Matterize Warband Upmix71 Hollow Masonry Loudmark Pan71 DownmixCheck QuickSolo71',
  'conjure': 'Conjure'}.items():
    for n in names.split(): FAMILY[n] = fam

TITLES = {'GoblinGate': 'Goblin Gate', 'SirLongbody': 'Sir Longbody', 'DownmixCheck': 'Downmix Check', 'ItsComing': "It's Coming"}
notes = json.load(open(os.path.join(os.path.dirname(__file__), 'notes.json')))
fams = notes['families']
plugins = []
for png in sorted(glob.glob(renders + '/*.png')):
    name = os.path.basename(png)[:-4]
    if '_preset' in name: continue
    paths = glob.glob(f'{ROOT}/plugins/*/{name}/VERSION')
    if not paths: continue
    vp = paths[0]; group = vp.split('/')[-3]
    im = Image.open(png).convert('RGB'); w, h = im.size
    im.thumbnail((1400, 1400)); im.save(f'{out}/img/{name}.webp', quality=84, method=6)
    n = notes['plugins'].get(name, {})
    fam = FAMILY.get(name, 'other')
    fl = []
    for i, f in enumerate(n.get('findings', []), 1):
        fl.append({'id': f'{name[:4].upper()}-{i}', 'sev': f[0], 'text': f[1]})
    plugins.append({'name': name, 'title': TITLES.get(name, re.sub(r'(?<=[a-z])(?=[A-Z])', ' ', name)), 'group': group, 'family': fam,
        'version': open(vp).read().strip(), 'size': f'{w // 2} × {h // 2}', 'img': f'img/{name}.webp',
        'path': f'plugins/{group}/{name}/', 'summary': n.get('summary', ''), 'findings': fl})
used = {p['family'] for p in plugins}
if 'other' in used: fams['other'] = {'name': 'Other', 'window': '', 'palette': ['#120d0f', '#1a1316', '#3a2a26', '#d9622e'], 'match': 'Not in the audit yet.', 'gaps': []}
order = ['kit', 'rite', 'cantrip', 'own', 'conjure', 'other']
fams = {k: fams[k] for k in order if k in fams and k in used}
rev = os.popen(f'git -C {ROOT} rev-parse --short HEAD').read().strip()
data = {'families': fams, 'plugins': plugins, 'stamp': f'{len(plugins)} editors rendered from {rev}, {datetime.date.today().isoformat()}'}
html = open(os.path.join(os.path.dirname(__file__), 'template.html')).read().replace('/*DATA*/', json.dumps(data, ensure_ascii=False))
open(out + '/index.html', 'w').write(html)
print(len(plugins), 'plugins;', sum(len(p['findings']) for p in plugins), 'findings;', 'unmapped:', [p['name'] for p in plugins if p['family'] == 'other'])
