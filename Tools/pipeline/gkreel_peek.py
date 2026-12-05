"""A strip of frames from reel GIFs, for a quick look: gkreel_peek.py <out.png> <first> <step> <count> <gif> [<gif> ...]"""
import sys
from PIL import Image, ImageSequence
out, first, step, count = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
rows = []
for p in sys.argv[5:]:
    fr = [f.convert('RGB') for f in ImageSequence.Iterator(Image.open(p))]
    pick = [fr[min(len(fr) - 1, first + i * step)] for i in range(count)]
    w, h = pick[0].size
    row = Image.new('RGB', (w * count, h))
    for i, f in enumerate(pick):
        row.paste(f, (i * w, 0))
    rows.append(row)
img = Image.new('RGB', (max(r.width for r in rows), sum(r.height for r in rows)))
y = 0
for r in rows:
    img.paste(r, (0, y)); y += r.height
if img.width > 2400:
    img = img.resize((2400, img.height * 2400 // img.width))
img.save(out)
