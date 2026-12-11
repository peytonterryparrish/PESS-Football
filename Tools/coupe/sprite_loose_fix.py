"""v0.18.2 loose marks (owner's board, 2026-12-11: loose_coach_mark, loose_ref_lump, loose_lino_ball all YES).

  C01  a one-colour stamp shaped like a euro sign at the same place in his east / north-east / north cells (the west and
       north-west frames mirror them): every stamp pixel goes (an exact match of the stamp's colour at the stamp's
       place), so where it touches a raised fist (celebrate_fist) the fist stays. Not his coach_celebrate east /
       north-east / north cells: there the stamp is melted into both hands and they need redrawing (on the board).
  R01  south/ref_whistle: the grey lump above his head.
  R02  every north-east cell (north-west mirrors them): the small ball by his feet.
A loose piece is a group of >= 4 visible pixels (alpha >= 128) at least 3 px from the cell's main figure
(Tools/coupe/sprite_loose.py); it goes with its faint fringe (its alpha > 0 group, if that never reaches the figure).
These atlases have no data sheets beside them (no _looks / _uv / _parts / _head / _hdops).

usage: python sprite_loose_fix.py <Sprites dir> [--dry]"""
import json, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

SPR = sys.argv[1]; DRY = "--dry" in sys.argv
N8 = np.ones((3, 3), bool)

def loose(cell):
    """mask of the loose pieces (and their faint fringe) in one cell"""
    A = cell[..., 3] >= 128
    lab, k = ndi.label(A, structure=N8)
    if k < 2: return np.zeros(A.shape, bool)
    sizes = ndi.sum(A, lab, range(1, k + 1)); main = int(np.argmax(sizes)) + 1
    dist = ndi.distance_transform_edt(lab != main)
    m = np.zeros(A.shape, bool)
    for i in range(1, k + 1):
        if i != main and sizes[i - 1] >= 4 and dist[lab == i].min() >= 3: m |= lab == i
    if not m.any(): return m
    fl, _ = ndi.label(cell[..., 3] > 0, structure=N8)
    for f in np.unique(fl[m]):
        grp = fl == f
        if not (grp & (lab == main)).any(): m |= grp          # its whole faint group, clear of the figure
        else: m |= ndi.binary_dilation(m, structure=N8) & grp & (dist >= 2)
    return m

def cells_of(d, names):
    return sorted({tuple(d["frames"][n][:2]) for n in names})

def fix(cid, pick):
    jp = os.path.join(SPR, f"{cid}.json"); pp = os.path.join(SPR, f"{cid}.png")
    d = json.load(open(jp)); im = Image.open(pp); assert im.mode == "RGBA", pp
    a = np.array(im); c = d["cell"]; total = 0; report = []
    for col, row, how in pick(d, a, c):
        cell = a[row * c:(row + 1) * c, col * c:(col + 1) * c]
        m = how(cell)
        if m.any():
            cell[m] = 0; total += int(m.sum()); report.append(((col, row), int(m.sum())))
    if not DRY and total: Image.fromarray(a, "RGBA").save(pp, optimize=False, compress_level=6)
    print(cid, "cells", len(report), "pixels", total, report[:6])
    return report

# ---- C01: the stamp ----
def c01(d, a, c):
    by = {}
    for k, v in d["frames"].items(): by.setdefault(tuple(v[:2]), []).append(k.split("/")[1])
    out = []
    for (col, row), poses in sorted(by.items()):
        if "coach_celebrate" in poses: continue      # melted into his hands: on the board for a redraw
        out.append((col, row, stamp))                # stamp() leaves any cell without the stamp alone
    return out
STAMP = None
def stamp(cell):
    y0, x0 = 5, 40; T = STAMP; on = T[..., 3] > 0
    win = cell[y0:y0 + T.shape[0], x0:x0 + T.shape[1]]
    hit = on & (win == T).all(-1)
    if hit.sum() < 30: hit[:] = False                # the stamp is 34-35 pixels: fewer is not the stamp
    m = np.zeros(cell.shape[:2], bool); m[y0:y0 + T.shape[0], x0:x0 + T.shape[1]] = hit
    return m

def r01(d, a, c): return [(col, row, loose) for col, row in cells_of(d, ["south/ref_whistle"])]
def r02(d, a, c): return [(col, row, loose) for col, row in cells_of(d, [k for k in d["frames"] if k.startswith("north-east/")])]

if __name__ == "__main__":
    # the stamp, taken from C01's east/idle cell (34 pixels of one colour); its 35-pixel twin differs by one pixel
    d = json.load(open(os.path.join(SPR, "C01.json"))); a = np.array(Image.open(os.path.join(SPR, "C01.png")).convert("RGBA"))
    col, row = d["frames"]["east/idle"][:2]; c = d["cell"]
    T = a[row * c + 5:row * c + 20, col * c + 40:col * c + 54].copy()
    vals = {tuple(v) for v in T[T[..., 3] > 0].tolist()}
    assert len(vals) == 1, "C01 stamp not found where expected (already removed?)"
    colour = np.array(next(iter(vals)), np.uint8)
    # widen the stamp to the union of both variants: any pixel of the stamp colour inside the stamp's box
    allc = [tuple(v[:2]) for k, v in d["frames"].items() if k.startswith(("east/", "north-east/", "north/"))]
    U = np.zeros(T.shape[:2], bool)
    for cc, rr in set(allc):
        w = a[rr * c + 5:rr * c + 20, cc * c + 40:cc * c + 54]
        if (w == colour).all(-1).sum() >= 30: U |= (w == colour).all(-1)
    STAMP = np.zeros_like(T); STAMP[U] = colour
    print("stamp pixels", int(U.sum()))
    fix("C01", c01); fix("R01", r01); fix("R02", r02)
