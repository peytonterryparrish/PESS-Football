"""Outfielder ball check: light (white/grey) pixels in the bottom 5 rows of the figure. Boots fill those rows; white
socks start above them; a football lying at the boot puts light pixels right on the ground line."""
import sys, glob, os
from PIL import Image
def low_light(im, rows=5):
    im = im.convert("RGBA"); a = im.getchannel("A"); bb = a.point(lambda v: 255 if v > 100 else 0).getbbox()
    if not bb: return 0
    px = im.load(); n = 0
    for y in range(bb[3] - rows, bb[3]):
        for x in range(bb[0], bb[2]):
            p = px[x, y]
            if p[3] > 100 and .3 * p[0] + .59 * p[1] + .11 * p[2] > 135 and max(p[:3]) - min(p[:3]) < 45: n += 1
    return n
if __name__ == "__main__":
    for d in sys.argv[1:]:
        print(d, [low_light(Image.open(f)) for f in sorted(glob.glob(os.path.join(d, "f*.png")))])
