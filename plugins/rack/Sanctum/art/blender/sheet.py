"""Contact sheet: the six faceplates at 1x, each labelled with its name, concept and focal point."""
import os, sys, textwrap
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); sys.path.insert(0, os.path.dirname(HERE))
import sart as S, specs6
def F(n, s): return ImageFont.truetype(os.path.join(S.FONTS, n), s)
def make(src_dir, out, scale=1):
    W1, H1 = 300 * scale, 1050 * scale; g = 44 * scale; top = 250 * scale
    W = 6 * W1 + 7 * g; H = top + H1 + 70 * scale
    sheet = Image.new("RGB", (W, H), (14, 12, 10)); d = ImageDraw.Draw(sheet)
    d.text((W / 2, 52 * scale), "SANCTUM  ·  SIX FACEPLATES FOR APPROVAL", font=F("CinzelBold.ttf", 34 * scale), fill=(200, 160, 90), anchor="mm")
    d.text((W / 2, 92 * scale), "Rendered in Blender: real geometry, aged PBR materials, top-left key light. Controls shown at sample values.", font=F("SpectralRegular.ttf", 17 * scale), fill=(150, 135, 115), anchor="mm")
    for i, s in enumerate(specs6.SIX):
        x = g + i * (W1 + g)
        im = Image.open(os.path.join(src_dir, s["name"].lower() + "_100.png")).convert("RGBA").resize((W1, H1), Image.LANCZOS)
        sheet.paste(im, (x, top), im)
        cx = x + W1 / 2
        d.text((cx, 140 * scale), s["name"], font=F("CinzelBold.ttf", 28 * scale), fill=(220, 180, 105), anchor="mm")
        d.text((cx, 172 * scale), s["concept"], font=F("IMFellEnglishItalic.ttf", 22 * scale), fill=(215, 200, 175), anchor="mm")
        for j, ln in enumerate(textwrap.wrap(s["focal"], 34)):
            d.text((cx, (200 + 19 * j) * scale), ln, font=F("SpectralRegular.ttf", 15 * scale), fill=(140, 128, 110), anchor="mm")
    d.text((W / 2, H - 32 * scale), "Shared family: brass slot screws, double engraved border, gilded title, the diamond-and-rule trim, maker's line. Material, colour, controls and layout differ per module.",
           font=F("SpectralRegular.ttf", 15 * scale), fill=(120, 108, 92), anchor="mm")
    sheet.save(out); print(out, sheet.size)
if __name__ == "__main__":
    make(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 1)
