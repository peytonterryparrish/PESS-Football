"""contact sheet of a folder of PNGs: look.py <glob> <out.png> [scale]"""
import sys, glob, os
from PIL import Image, ImageDraw
fs = sorted(glob.glob(sys.argv[1])); s = float(sys.argv[3]) if len(sys.argv) > 3 else 4; W = Image.new('RGB', (1900, 1700), (90, 110, 90)); x = y = h = 0; d = ImageDraw.Draw(W)
for f in fs:
    im = Image.open(f).convert('RGBA'); im = im.resize((max(1, int(im.width * s)), max(1, int(im.height * s))), 0 if s >= 1 else 1)
    if x + im.width > 1900: x = 0; y += h + 16; h = 0
    d.text((x, y), os.path.basename(f)[:-4], fill=(255, 255, 0)); W.paste(im, (x, y + 12), im); x += im.width + 10; h = max(h, im.height)
W.crop((0, 0, 1900, min(1700, y + h + 20))).save(sys.argv[2])
