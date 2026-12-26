"""Draws the Time Explorer program icon (cpp/TimeExplorer.ico): a clock face on an expanding-universe ring."""
import math
import os
import sys

from PIL import Image, ImageDraw

out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "cpp", "TimeExplorer.ico")
S = 1024
im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
d.rounded_rectangle([40, 40, S - 40, S - 40], radius=200, fill=(27, 42, 65, 255))
c = S / 2
for r, col in [(400, (37, 125, 224, 255)), (330, (0, 184, 148, 255))]:   # rings = expansion
    d.ellipse([c - r, c - r, c + r, c + r], outline=col, width=34)
d.ellipse([c - 250, c - 250, c + 250, c + 250], fill=(247, 248, 250, 255))
for k in range(12):                                                     # hour marks
    a = k * math.pi / 6
    r1, r2 = (190, 235) if k % 3 else (160, 235)
    d.line([c + r1 * math.sin(a), c - r1 * math.cos(a), c + r2 * math.sin(a), c - r2 * math.cos(a)],
           fill=(27, 42, 65, 255), width=26 if k % 3 == 0 else 16)
for ang, ln, w, col in [(300, 140, 40, (27, 42, 65, 255)), (60, 200, 26, (244, 114, 48, 255))]:  # hands
    a = math.radians(ang)
    d.line([c, c, c + ln * math.sin(a), c - ln * math.cos(a)], fill=col, width=w)
d.ellipse([c - 34, c - 34, c + 34, c + 34], fill=(244, 114, 48, 255))
im.save(out, sizes=[(16, 16), (20, 20), (24, 24), (32, 32), (40, 40), (48, 48), (64, 64), (128, 128), (256, 256)])
im.resize((256, 256), Image.LANCZOS).save(os.path.splitext(out)[0] + "_preview.png")
print("wrote", out)
