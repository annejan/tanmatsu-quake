# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
#
# Usage: python3 tools/mkicon.py metadata
# Draws the app icon: a riveted rust-brown metal tile with a glowing rune.
# Original art: not id Software's Quake logo.
import math, sys
from PIL import Image, ImageDraw, ImageFilter

S = 512
out = sys.argv[1]

img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
# tile: dark rusted metal, a lighter plate inside
d.rounded_rectangle((8, 8, S - 8, S - 8), radius=72, fill=(58, 40, 28, 255))
d.rounded_rectangle((44, 44, S - 44, S - 44), radius=40, fill=(92, 64, 42, 255))
d.rounded_rectangle((8, 8, S - 8, S - 8), radius=72, outline=(24, 16, 10, 255), width=14)
# rivets in the corners and the middle of each side
for x, y in [(80, 80), (S - 80, 80), (80, S - 80), (S - 80, S - 80), (S // 2, 26 + 0), (S // 2, S - 26)]:
    if y in (26, S - 26):
        continue
    d.ellipse((x - 16, y - 16, x + 16, y + 16), fill=(40, 28, 20, 255))
    d.ellipse((x - 11, y - 13, x + 9, y + 7), fill=(150, 112, 80, 255))

# the rune: a downward triangle split by a vertical stroke, in orange
c = S / 2
def rune(draw, colour, w):
    r = 150
    pts = [(c + r * math.cos(math.radians(a)), c + 20 + r * math.sin(math.radians(a))) for a in (210, 330, 90)]
    draw.line(pts + [pts[0]], fill=colour, width=w, joint="curve")
    draw.line([(c, c - 170), (c, c + 200)], fill=colour, width=w)

glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
rune(ImageDraw.Draw(glow), (255, 120, 20, 200), 54)
glow = glow.filter(ImageFilter.GaussianBlur(18))
img.alpha_composite(glow)
rune(d, (255, 170, 60, 255), 26)
rune(d, (255, 236, 180, 255), 8)

for size in (16, 32, 64):
    img.resize((size, size), Image.LANCZOS).save(f"{out}/icon{size}.png")
