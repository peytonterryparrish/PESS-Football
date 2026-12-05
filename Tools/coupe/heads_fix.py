"""v0.17 heads: hand fixes on picked PixelLab head drawings (the owner's notes on the heads board, 2026-12-05).

  python -I Tools/coupe/heads_fix.py moustache     colombia_8's big blond afro keeps his black moustache

The big blond afro (heads_catalogue PICKS seed 12) came back from /generate-8-rotations-v3 with a clean-shaven front view
and a dark-brown chin tuft on the side views; his portrait has a thick black moustache. The fix is drawn by hand, pixel by
pixel, on the 256 px drawings (the takes' scale), and written as seed 13 (rot_s13_<dir>.png) so the PixelLab originals stay:
  - front (south): a two-row black moustache over the upper lip, its ends drooping one row at the corners of the mouth;
  - three-quarter and side views: the dark-brown tuft at the mouth and chin goes black (two tones, as drawn).
The back views are copied unchanged.
"""
import os, sys, json
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
ART = os.path.join(ROOT, "ArtWork", "heads")
DIRS8 = ["south", "south-east", "east", "north-east", "north", "north-west", "west", "south-west"]
BLACK, BLACK_HI = (20, 15, 15), (40, 31, 30)
DARKS = {(0x3b, 0x1c, 0x11): BLACK, (0x4c, 0x20, 0x01): BLACK, (0x58, 0x27, 0x06): BLACK_HI, (0x62, 0x30, 0x03): BLACK_HI,
         (0x82, 0x1b, 0x25): BLACK_HI, (0x7b, 0x14, 0x16): BLACK_HI}
# where his mouth and chin tuft are in each view (x0, y0, x1, y1 inclusive, 256 px canvas)
TUFT = {"south-east": (131, 100, 137, 106), "south-west": (117, 100, 123, 105), "east": (136, 101, 139, 106), "west": (114, 101, 117, 108)}


def moustache():
    src, dst = 12, 13
    d = os.path.join(ART, "afro_blond_big")
    n = 0
    for di in DIRS8:
        a = np.array(Image.open(os.path.join(d, "rot_s%d_%s.png" % (src, di))).convert("RGBA"))
        if di == "south":
            # over the upper lip (the face is x 122-132, the mouth at y 102): a full row and a row with the drooping ends
            for x in range(124, 131): a[101, x, :3] = BLACK; n += 1
            for x in (123, 124, 130, 131): a[102, x, :3] = BLACK; n += 1
            for x in (125, 129): a[102, x, :3] = BLACK_HI; n += 1
            for x in range(125, 130): a[100, x, :3] = BLACK_HI; n += 1     # its top edge, catching the light
        elif di in TUFT:
            x0, y0, x1, y1 = TUFT[di]
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    c = tuple(int(v) for v in a[y, x, :3])
                    if a[y, x, 3] and c in DARKS: a[y, x, :3] = DARKS[c]; n += 1
        Image.fromarray(a, "RGBA").save(os.path.join(d, "rot_s%d_%s.png" % (dst, di)))
    json.dump({"head": "afro_blond_big", "seed": dst, "from": "rot_s%d (PixelLab), black moustache drawn by hand (heads_fix.py)" % src},
              open(os.path.join(d, "meta_s%d.json" % dst), "w"))
    print("afro_blond_big: rot_s%d with the black moustache, %d pixels drawn" % (dst, n))


if __name__ == "__main__":
    {"moustache": moustache}[sys.argv[1]]()
