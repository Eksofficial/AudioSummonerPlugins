"""Contact sheet of the fifteen redesigned faceplates (50% previews), two rows, each labelled with name, concept and focal point."""
import os, sys, textwrap
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.dirname(HERE))
from sheet import F
import specs16
def make(src_dir, out):
    W1, H1, g, head, cap = 300, 1050, 36, 120, 150
    rows = [specs16.FIFTEEN[:8], specs16.FIFTEEN[8:]]
    W = 8 * W1 + 9 * g; H = head + 2 * (cap + H1 + 30)
    sheet = Image.new("RGB", (W, H), (14, 12, 10)); d = ImageDraw.Draw(sheet)
    d.text((W / 2, 50), "SANCTUM  ·  THE OTHER FIFTEEN", font=F("CinzelBold.ttf", 34), fill=(200, 160, 90), anchor="mm")
    d.text((W / 2, 88), "Blender previews at half size, same light, engraving, screws and trim as the approved six. Lamps and glows shown lit.", font=F("SpectralRegular.ttf", 17), fill=(150, 135, 115), anchor="mm")
    for r, row in enumerate(rows):
        y0 = head + r * (cap + H1 + 30); off = (W - (len(row) * W1 + (len(row) - 1) * g)) / 2
        for i, s in enumerate(row):
            x = int(off + i * (W1 + g)); cx = x + W1 / 2
            im = Image.open(os.path.join(src_dir, f"pv_{s['name'].lower()}_50.png")).convert("RGBA").resize((W1, H1), Image.LANCZOS)
            sheet.paste(im, (x, y0 + cap), im)
            d.text((cx, y0 + 28), s["name"], font=F("CinzelBold.ttf", 26), fill=(220, 180, 105), anchor="mm")
            d.text((cx, y0 + 60), s["concept"], font=F("IMFellEnglishItalic.ttf", 21), fill=(215, 200, 175), anchor="mm")
            for j, ln in enumerate(textwrap.wrap(s["focal"], 36)[:3]):
                d.text((cx, y0 + 88 + 18 * j), ln, font=F("SpectralRegular.ttf", 14), fill=(140, 128, 110), anchor="mm")
    sheet.save(out, quality=90); print(out, sheet.size)
if __name__ == "__main__":
    make(sys.argv[1], sys.argv[2])
