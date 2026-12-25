# Puts the rendered frames on the dark tile, draws the hand, and writes one GIF per toy and the grid.
#   python3 -I compose.py <framedir> <frames> <fps> <outdir> [grid-name]
import sys, os, json, glob, subprocess, tempfile
from PIL import Image, ImageDraw, ImageFont

SRC, NF, FPS, OUT = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]), sys.argv[4]; GRID = sys.argv[5] if len(sys.argv) > 5 else 'all-toys'
NAMES = ['relic', 'codex', 'dust', 'iron', 'strings', 'breath', 'choir', 'flame', 'idol', 'witness', 'legion']
HINT = dict(relic='Drag the heights: partials', codex='Pull the ribbon: Morph', dust='Drag the sand: Position', iron='Pull the mallet: Strike',
            strings='Pluck, then bow', breath='Squeeze the bellows: Pressure', choir='Stretch: Throat. Widen: Open', flame='Raise a flame: its Level',
            idol='Rings turn; tilt one: FM', witness='Move the collars: Start, End', legion='Spin the table: choose a model')
BG = (14, 15, 19, 255); LINE = (58, 61, 70, 255)
font = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', s)

def hand(img, h):
    if not h: return
    S = 4; r = img.width * .036; x, y, down = h
    pad = int(r * 2.2); big = Image.new('RGBA', (pad * 2 * S, pad * 2 * S)); d = ImageDraw.Draw(big); c = pad * S
    ring = lambda rr, col, w: d.ellipse([c - rr * S, c - rr * S, c + rr * S, c + rr * S], outline=col, width=max(1, int(w * S)))
    if down:
        ring(r * 1.55, (255, 255, 255, 110), r * .14)
        d.ellipse([c - r * .8 * S, c - r * .8 * S, c + r * .8 * S, c + r * .8 * S], fill=(255, 255, 255, 215), outline=(10, 10, 14, 255), width=int(r * .18 * S))
    else:
        ring(r * .98, (10, 10, 14, 255), r * .36); ring(r * .90, (255, 255, 255, 230), r * .20)
    img.alpha_composite(big.resize((pad * 2, pad * 2), Image.LANCZOS), (int(x) - pad, int(y) - pad))

def frames(name):
    hands = {}
    for f in glob.glob(f'{SRC}/{name}_hands_*.json'): hands.update(json.load(open(f)))
    out = []
    for i in range(NF):
        art = Image.open(f'{SRC}/{name}_{i:03d}.png').convert('RGBA'); base = Image.new('RGBA', art.size, BG); base.alpha_composite(art); hand(base, hands.get(str(i))); out.append(base)
    return out

def save(path, seq):
    # ffmpeg makes one palette for the whole loop, which keeps the small bright colours that PIL loses
    with tempfile.TemporaryDirectory() as t:
        for i, f in enumerate(seq): f.convert('RGB').save(f'{t}/{i:03d}.png', compress_level=1)
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-framerate', str(FPS), '-i', f'{t}/%03d.png', '-filter_complex',
                        '[0:v]split[a][b];[a]palettegen=max_colors=255:stats_mode=full[p];[b][p]paletteuse=dither=none:diff_mode=rectangle', '-loop', '0', path], check=True)

def card(art, name, W, ah):
    top = int(W * .10); bot = int(W * .10)
    c = Image.new('RGBA', (W, top + ah + bot), BG); d = ImageDraw.Draw(c)
    c.alpha_composite(art.resize((W, ah), Image.LANCZOS), (0, top))
    d.text((W * .04, top * .28), name.title(), font=font(int(W * .062)), fill=(236, 236, 240, 255))
    d.text((W / 2, top + ah + bot * .45), HINT[name], font=font(int(W * .050)), fill=(170, 173, 184, 255), anchor='mm')
    d.rounded_rectangle([1, 1, W - 2, c.height - 2], radius=int(W * .03), outline=LINE, width=2)
    return c

os.makedirs(OUT, exist_ok=True)
have = [n for n in NAMES if len(glob.glob(f'{SRC}/{n}_[0-9]*.png')) >= NF]
allf = {n: frames(n) for n in have}
for n in have: save(f'{OUT}/{n}.gif', [card(f, n, 720, 490) for f in allf[n]])
if len(have) == 11:
    TW, AH = 360, 245; th = TW // 10 * 2 + AH
    grid = []
    for i in range(NF):
        g = Image.new('RGBA', (TW * 3 + 16, th * 4 + 20), (22, 23, 28, 255))
        for k, n in enumerate(NAMES): g.alpha_composite(card(allf[n][i], n, TW, AH), (4 + (k % 3) * (TW + 4), 4 + (k // 3) * (th + 4)))
        d = ImageDraw.Draw(g); x, y = 4 + 2 * (TW + 4) + TW // 2, 4 + 3 * (th + 4) + th // 2
        d.ellipse([x - 16, y - 60, x + 16, y - 28], fill=(255, 255, 255, 215), outline=(10, 10, 14, 255), width=4)
        d.text((x, y), 'The white dot is\nyour hand', font=font(22), fill=(236, 236, 240, 255), anchor='mm', align='center')
        grid.append(g)
    save(f'{OUT}/{GRID}.gif', grid)
print('wrote', len(have))
