"""v0.17 heads: hand fixes on picked PixelLab head drawings (the owner's notes on the heads board, 2026-12-05).

  python -I Tools/coupe/heads_fix.py moustache     colombia_8's big blond afro keeps his black moustache

The big blond afro (heads_catalogue PICKS seed 12) came back from /generate-8-rotations-v3 with a clean-shaven front view
and a dark-brown chin tuft on the side views; his portrait has a thick black moustache. The fix is drawn by hand, pixel by
pixel, on the 256 px drawings (the takes' scale), and written as seed 13 (rot_s13_<dir>.png) so the PixelLab originals stay:
  - front (south): a two-row black moustache over the upper lip, its ends drooping one row at the corners of the mouth;
  - three-quarter and side views: the dark-brown tuft PixelLab drew from the upper lip down over the chin read as a goatee
    at game scale (Fable audit H7); the rows under the nose go black (the moustache, 2 rows as in front), the chin below
    is repainted in his skin tones (its outer pixel the face's outline colour, its bottom row the jaw's shadow), and what
    of the tuft hung below the jaw is cleared.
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
# per view (256 px canvas, inclusive): MOUS rows under the nose (y, x0, x1) where every dark pixel goes black; CHIN the rows
# below the mouth (y0, y1, x0, x1, side: +1 he faces screen-right, the outline is the row's last pixel, -1 the first) where the
# tuft's near-black pixels become skin; DROP the tuft hanging below the jaw (y0, y1, x0, x1), cleared
MOUS = {"south-east": [(101, 134, 137), (102, 134, 138)], "east": [(101, 138, 140), (102, 137, 140)],
        "west": [(101, 114, 115), (102, 114, 116)], "south-west": [(101, 121, 125), (102, 121, 123)]}
CHIN = {"south-east": (103, 106, 133, 137, 1), "east": (103, 106, 137, 139, 1), "west": (103, 106, 114, 117, -1),
        "south-west": (103, 106, 119, 125, -1)}
DROP = {"east": (107, 107, 137, 139), "west": (107, 108, 113, 118)}
SKIN, SKIN_SH, OUTLINE, JAW = (0xf5, 0x8e, 0x56), (0xe3, 0x79, 0x43), (0xbc, 0x3f, 0x1c), (0x99, 0x3d, 0x23)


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
        elif di in MOUS:
            dark = lambda y, x, lim: a[y, x, 3] > 100 and int(a[y, x, :3].max()) < lim
            for y, x0, x1 in MOUS[di]:
                for x in range(x0, x1 + 1):
                    if dark(y, x, 0xa0): a[y, x, :3] = BLACK; n += 1
            y0, y1, x0, x1, side = CHIN[di]
            for y in range(y0, y1 + 1):
                xs = np.nonzero(a[y, :, 3] > 100)[0]
                edge = xs.max() if side > 0 else xs.min()
                for x in range(x0, x1 + 1):
                    if not dark(y, x, 0x60): continue
                    a[y, x, :3] = OUTLINE if x == edge else JAW if y == y1 else SKIN_SH if y == y1 - 1 else SKIN; n += 1
            if di in DROP:
                y0, y1, x0, x1 = DROP[di]
                for y in range(y0, y1 + 1):
                    for x in range(x0, x1 + 1):
                        if dark(y, x, 0x60): a[y, x] = 0; n += 1
        Image.fromarray(a, "RGBA").save(os.path.join(d, "rot_s%d_%s.png" % (dst, di)))
    json.dump({"head": "afro_blond_big", "seed": dst, "from": "rot_s%d (PixelLab), black moustache drawn by hand (heads_fix.py)" % src},
              open(os.path.join(d, "meta_s%d.json" % dst), "w"))
    print("afro_blond_big: rot_s%d with the black moustache, %d pixels drawn" % (dst, n))


if __name__ == "__main__":
    {"moustache": moustache}[sys.argv[1]]()
