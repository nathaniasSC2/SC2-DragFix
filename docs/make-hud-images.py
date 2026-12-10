"""Draws the HUD-zone pictures for the front page from the outline the DLL itself uses.

    python docs/make-hud-images.py <terran.jpg> <protoss.jpg> <zerg.jpg>

Each input is a 16:9 in-game frame of that race's console (the game's own error screenshots
work). Writes docs/hud-zone.jpg (Terran, with the two unconfirmed frame bars dashed) and
docs/hud-zone-all-races.jpg (the same outline on all three consoles). Needs Pillow.
"""
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

DOCS = Path(__file__).resolve().parent
HEADER = (DOCS.parent / "fix" / "hud_outline.h").read_text()
start = HEADER.index("kHudDefault[]")
block = HEADER[start:HEADER.index("};", start)]
# (x from, x to, zone from this height down), as fractions of the window
STEPS = [tuple(float(v) / 100 for v in m)
         for m in re.findall(r"\{\s*([\d.]+),\s*([\d.]+),\s*([\d.]+)\s*\}", block)]
assert len(STEPS) == 7, STEPS
# The two decorative frame bars inside the zone (left of the clock, above the command card):
# never confirmed to block a camera drag. Their tops are the outline; they are ~2.1% tall.
BARS = [(STEPS[1][0], STEPS[1][2], STEPS[1][1], STEPS[1][2] + 0.021),
        (STEPS[5][0], STEPS[5][2], STEPS[5][1], STEPS[5][2] + 0.021)]

Y0, OUTW = 0.62, 1600          # show the bottom 38% of the frame, 1600 px wide


def font(size, bold=False):
    try:
        return ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf", size)
    except OSError:
        return ImageFont.load_default()


def dashed_rect(d, box, color, width=3, dash=12, gap=8):
    (x0, y0), (x1, y1) = box
    for (ax, ay, bx, by) in [(x0, y0, x1, y0), (x1, y0, x1, y1), (x1, y1, x0, y1), (x0, y1, x0, y0)]:
        length = max(abs(bx - ax), abs(by - ay))
        t = 0.0
        while t < length:
            e = min(t + dash, length)
            f0, f1 = t / length, e / length
            d.line([(ax + (bx - ax) * f0, ay + (by - ay) * f0), (ax + (bx - ax) * f1, ay + (by - ay) * f1)],
                   fill=color, width=width)
            t += dash + gap


def draw(path, mark_bars):
    im = Image.open(path).convert("RGB")
    w, h = im.size
    if abs(w / h - 16 / 9) > 0.02:
        sys.exit(f"{path} is {w}x{h}, not 16:9")
    crop = im.crop((0, int(h * Y0), w, h))
    crop = crop.resize((OUTW, round(crop.height * OUTW / crop.width)), Image.LANCZOS).convert("RGBA")
    ch = crop.height

    def px(xf, yf):
        return (xf * OUTW, (yf - Y0) / (1 - Y0) * ch)

    overlay = Image.new("RGBA", crop.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(overlay)
    poly = [px(0, 1)]
    for xa, xb, y in STEPS:
        poly += [px(xa, y), px(xb, y)]
    poly += [px(1, 1)]
    d.polygon(poly, fill=(40, 220, 90, 85))
    d.line(poly[1:-1], fill=(60, 255, 120, 255), width=3)
    if mark_bars:
        for xa, ya, xb, yb in BARS:
            dashed_rect(d, (px(xa, ya), px(xb, yb)), (255, 255, 255, 255))
    return Image.alpha_composite(crop, overlay).convert("RGB")


def labelled(img, text):
    head = Image.new("RGB", (OUTW, 46), (18, 18, 22))
    ImageDraw.Draw(head).text((14, 6), text, font=font(26, bold=True), fill=(255, 255, 255))
    out = Image.new("RGB", (OUTW, head.height + img.height))
    out.paste(head, (0, 0))
    out.paste(img, (0, head.height))
    return out


if len(sys.argv) != 4:
    sys.exit(__doc__)
terran, protoss, zerg = sys.argv[1:]
draw(terran, mark_bars=True).save(DOCS / "hud-zone.jpg", quality=88)
parts = [labelled(draw(p, mark_bars=False), name) for p, name in [(terran, "Terran"), (protoss, "Protoss"), (zerg, "Zerg")]]
gap = 12
sheet = Image.new("RGB", (OUTW, sum(p.height for p in parts) + gap * (len(parts) - 1)), (0, 0, 0))
y = 0
for p in parts:
    sheet.paste(p, (0, y))
    y += p.height + gap
sheet.save(DOCS / "hud-zone-all-races.jpg", quality=85)
print("wrote", DOCS / "hud-zone.jpg", "and", DOCS / "hud-zone-all-races.jpg")
