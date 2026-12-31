#!/usr/bin/env python3
"""TIME BRAWL's box art: the picture the CHGame's visual menu shows for the
game (docs/cart.png, packed into TIMEBRWL.CHG with --image).

The four heroes in front of a time portal over the city, under the title.
It follows the menu's picture rule: 128x128, at most 11 colours besides
#FF00FF (the menu's rainbow colour, used for the portal's outer ring, so it
shimmers) and the menu's four (#FFF4D6, #808080, #000000, #D62020). Rows
110-119 are left plain: the install bar goes there.

    python3 tools/cart_art.py [path/to/CHGame/repo]   (default ../sdk)
"""
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SDK = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "..", "sdk")
sys.path.insert(0, os.path.join(SDK, "tools"))
sys.path.insert(0, HERE)
import boxart as house          # noqa: E402  (the CHGame repo's tools: the display font, the rule check)
import sprites                  # noqa: E402  (this game's sprite art)

# The menu's free colours.
BLACK, GREY, CREAM, RED, RAINBOW = (0, 0, 0), (128, 128, 128), (255, 244, 214), (214, 32, 32), (255, 0, 255)
# Our eleven.
SKY, SKY2, CITY = (0x33, 0x22, 0x55), (0x44, 0x33, 0x66), (0x55, 0x44, 0x77)
GLOW, SKIN, BLUE = (0xFF, 0xDD, 0x66), (0xFF, 0xBB, 0x88), (0x33, 0x77, 0xEE)
GREEN, DARK, WHITE = (0x55, 0xBB, 0x44), (0x22, 0x22, 0x33), (0xFF, 0xFF, 0xFF)
GOLD, ORANGE = (0xFF, 0xCC, 0x33), (0xEE, 0x88, 0x44)

im = Image.new("RGB", (128, 128), SKY)
d = ImageDraw.Draw(im)
px = im.load()

# The sky, darker at the top, and the city.
for y in range(30, 90):
    for x in range(128):
        if y > 52 or (x + y) % 2 == 0 and y > 40:
            px[x, y] = SKY2
for i, (bx, bw, bh) in enumerate([(-4, 22, 40), (16, 18, 52), (32, 24, 34), (54, 20, 46),
                                  (72, 26, 38), (96, 18, 50), (112, 20, 36)]):
    top = 96 - bh
    d.rectangle([bx, top, bx + bw - 1, 95], fill=CITY)
    for wy in range(top + 4, 92, 6):
        for wx in range(bx + 3, bx + bw - 3, 5):
            if (wx * 7 + wy * 3 + i) % 4:
                d.rectangle([wx, wy, wx + 1, wy + 2], fill=GLOW)

# The time portal behind the heroes.
for r, c in [(46, RAINBOW), (40, BLUE), (33, GREEN), (26, CREAM), (19, WHITE)]:
    d.ellipse([64 - r, 70 - r * 3 // 4, 64 + r, 70 + r * 3 // 4], fill=c)

# The street.
d.rectangle([0, 96, 127, 127], fill=GREY)
d.line([0, 96, 127, 96], fill=CREAM)
for x in range(-6, 128, 22):
    d.rectangle([x, 122, x + 10, 123], fill=GLOW)


def put(rows, x, y, remap, flip=False, sc=2):
    for r, row in enumerate(rows):
        for c, ch in enumerate(row):
            role = sprites.ROLES[ch]
            if not role:
                continue
            cc = len(row) - 1 - c if flip else c
            d.rectangle([x + cc * sc, y + r * sc, x + cc * sc + sc - 1, y + r * sc + sc - 1], fill=remap[role])


def hero(cx, feet, head, main, accent, flip=False):
    remap = [None, BLACK, main, DARK, SKIN, WHITE, accent, DARK]
    body = sprites.BODY["WALK1"]
    top = feet - len(body) * 2
    put(body, cx - 12, top, remap, flip)
    hd = sprites.HEAD[head]
    put(hd, cx - 8 + (-2 if flip else 2), top - (len(hd) - 1) * 2, remap, flip)
    return top


def thick(x0, y0, x1, y1, c, w):
    d.line([x0, y0, x1, y1], fill=c, width=w)


# The swordsman, far left, sword raised.
t = hero(18, 106, "SWORD", BLUE, RED)
thick(22, t + 6, 29, t - 2, BLACK, 5); thick(22, t + 6, 29, t - 2, BLUE, 3)
thick(30, t - 2, 40, t - 22, BLACK, 3); thick(30, t - 3, 40, t - 23, WHITE, 1)
thick(26, t - 4, 33, t + 1, GOLD, 2)
d.rectangle([27, t - 5, 32, t + 0], fill=SKIN, outline=BLACK)

# The gentleman, far right, facing in, cane twirling up.
t = hero(110, 106, "CANE", GREEN, GOLD, flip=True)
thick(106, t + 6, 98, t + 0, BLACK, 5); thick(106, t + 6, 98, t + 0, GREEN, 3)
thick(97, t - 1, 90, t - 20, BLACK, 3)
d.ellipse([94, t - 5, 100, t + 1], fill=GOLD, outline=BLACK)

# The brawler, front, gloves up.
t = hero(50, 112, "FISTS", RED, GOLD)
for (sx, gx, gy) in [(46, 38, t + 8), (54, 64, t + 2)]:
    thick(sx, t + 6, gx, gy, BLACK, 5); thick(sx, t + 6, gx, gy, SKIN, 3)
    d.rectangle([gx - 4, gy - 4, gx + 4, gy + 4], fill=BLACK)
    d.rectangle([gx - 3, gy - 3, gx + 3, gy + 3], fill=WHITE)
    d.rectangle([gx + 1, gy - 3, gx + 3, gy - 1], fill=RED)

# The yo-yo kid, front, facing in, the yo-yo flung out on its string,
# the propeller spinning.
t = hero(80, 112, "YOYO", GOLD, RED, flip=True)
thick(76, t + 6, 70, t - 2, BLACK, 5); thick(76, t + 6, 70, t - 2, GOLD, 3)
d.rectangle([68, t - 4, 72, t], fill=SKIN, outline=BLACK)
d.line([70, t - 2, 66, t - 26], fill=DARK)
d.ellipse([62, t - 30, 70, t - 22], fill=RED, outline=BLACK)
d.point([66, t - 26], fill=WHITE)
hx, hy = 81, t - 7 * 2 - 1                           # just above the cap
d.rectangle([hx - 1, hy - 2, hx, hy], fill=BLACK)
d.rectangle([hx - 8, hy - 4, hx + 7, hy - 3], fill=RED)
d.point([hx - 8, hy - 4], fill=BLACK); d.point([hx + 7, hy - 4], fill=BLACK)

# The title, in the CHGame's display lettering: gold, outlined, red shadow.
def lettering(s, y, scale):
    rows = house.text_rows(s, scale)
    w, h = len(rows[0]), len(rows)
    x0 = 64 - w // 2
    on = lambda x, y: 0 <= y < h and 0 <= x < w and rows[y][x] == "#"
    for yy in range(-1, h + 2):
        for xx in range(-1, w + 2):
            if on(xx, yy):
                continue
            if on(xx - 1, yy - 1) and not any(on(xx + a, yy + b) for a in (-1, 0, 1) for b in (-1, 0, 1) if (a, b) != (-1, -1)):
                px[x0 + xx, y + yy] = RED
            elif any(on(xx + a, yy + b) for a in (-1, 0, 1) for b in (-1, 0, 1)):
                px[x0 + xx, y + yy] = BLACK
    for yy in range(h):
        c = WHITE if yy < max(2, h // 6) else GOLD if yy < h * 2 // 3 else ORANGE
        for xx in range(w):
            if on(xx, yy):
                px[x0 + xx, y + yy] = c
    # the shadow, a pixel down and right
    for yy in range(h + 1):
        for xx in range(w + 1):
            if not on(xx, yy) and on(xx - 1, yy - 1) and px[x0 + xx, y + yy] != BLACK:
                px[x0 + xx, y + yy] = RED
    return h


h = lettering("TIME", 3, 2)
lettering("BRAWL", 3 + h + 2, 2)

out = os.path.join(ROOT, "docs", "cart.png")
house.save(im, out)
print("wrote", out)
