#!/usr/bin/env python3
"""Draw mac/icon.png (1024 px): Sammy above the curve of The Drop, with the goal flag."""
import math, sys
from PIL import Image, ImageDraw
S = 1024; im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
d.rounded_rectangle((70, 70, S - 70, S - 70), radius=200, fill=(20, 23, 30, 255))
# the drop: ledge, rounded edge, fall, curved bottom, ramp lip
path = [(150, 330), (300, 330)]
path += [(300 + 60 * math.cos(math.radians(a)), 390 + 60 * math.sin(math.radians(a))) for a in range(-90, 1, 10)]
path += [(360, 560)]
path += [(560 + 200 * math.cos(math.radians(a)), 560 + 200 * math.sin(math.radians(a))) for a in range(180, 89, -6)]
path += [(560 + 200 * math.cos(math.radians(a)), 560 + 200 * math.sin(math.radians(a))) for a in range(90, 49, -6)]
d.line([(x, y + 16) for x, y in path], fill=(163, 50, 42, 255), width=22, joint='curve')
d.line(path, fill=(214, 217, 224, 255), width=22, joint='curve')
# goal ledge and flag
d.line([(700, 600), (900, 600)], fill=(47, 143, 67, 255), width=22); d.line([(700, 584), (900, 584)], fill=(111, 207, 122, 255), width=22)
d.rectangle((796, 430, 804, 584), fill=(111, 207, 122, 255)); d.polygon([(804, 430), (870, 455), (804, 480)], fill=(111, 207, 122, 255))
# Sammy, mid-jump with speed lines
k = 9; x, y = 620, 470
def R(ox, oy, w, h, c): d.rectangle((x + ox * k, y + oy * k, x + (ox + w) * k, y + (oy + h) * k), fill=c)
for i in range(1, 4): d.line([(x - (8 + i * 5) * k, y - (10 + i * 6) * k), (x - (18 + i * 7) * k, y - (10 + i * 6) * k)], fill=(79, 209, 232, 255), width=14)
d.ellipse((x - 5 * k, y - 10 * k, x + 5 * k, y), fill=(17, 17, 17, 255), outline=(232, 232, 232, 255), width=12)
R(-1, -14, 2, 6, (59, 111, 216, 255)); R(-5, -28, 10, 14, (242, 194, 48, 255)); R(4, -25, 4, 5, (59, 111, 216, 255)); R(-4, -37, 8, 8, (242, 194, 48, 255)); R(0, -35, 4, 2, (26, 26, 26, 255))
im.save(sys.argv[1])
