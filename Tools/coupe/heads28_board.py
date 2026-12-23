"""heads28_board.py <out folder>: the fifty own looks for the owner's yes: each man's card beside him as the game draws him (front, running, back). Two pages of 25."""
import os, sys, json
import numpy as np
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); ROOT = os.path.dirname(os.path.dirname(HERE))
import heads as H, heads_checks as HC
import heads28, heads27, looks as LK, kits2 as K2
LD = LK.load_data()
W = H.W98A; R = "player_tk23"; A = np.asarray(Image.open(os.path.join(W, R + ".png")).convert("RGBA")); O = np.asarray(Image.open(os.path.join(W, R + "_hdops.png")).convert("RGBA"))
F = json.load(open(os.path.join(W, R + ".json")))["frames"]; HJ = json.load(open(os.path.join(W, R + "_heads.json"))); sc = HJ.get("scale", 1.)
UV = np.asarray(Image.open(os.path.join(W, R + "_uv.png")).convert("RGB")); LM = np.asarray(Image.open(os.path.join(W, R + "_looks.png")).convert("RGBA")); HL = np.asarray(Image.open(os.path.join(W, "heads_looks.png")).convert("RGBA"))
def hcell(head, di, an, low, lk):
    js, a = HC.lib(); g = js["angles"]; bi = min(range(len(g)), key=lambda i: abs((an - g[i] + 180) % 360 - 180)); r = js["heads"][head][di * len(g) + bi][1 if low else 0]
    if not r: return None
    x, y, w, h, px, py = r; q = (slice(y, y + h), slice(x, x + w)); return LK.apply(a[q], HL[q], LD, lk), (px, py)
def fig(head, n, k=2, man=None, kit=None):
    x, y, w, h = [int(v) for v in (F[n][0], F[n][1], F[n][3], F[n][4])]; a = HJ["frames"][n]; s = (slice(y, y + h), slice(x, x + w)); o = O[s]
    lk = LD["players"].get(man); crop = H.apply_ops(LK.apply(K2.recolour2(A[s], UV[s], K2.strip_of(kit, "home")), LM[s], LD, lk), np.where(o[..., 3] > 0, o[..., 0], 0), o[..., 1].astype(int) - 128, o[..., 2].astype(int) - 128); di, an = int(a[0]), int(a[1])
    im = Image.fromarray(H.compose(crop, None, {"upper": hcell(head, di, an, False, lk), "lower": hcell(head, di, max(-30, min(30, an)), True, lk)}, {"P": (a[2], a[3])}, pad=30)); im = im.crop(im.getbbox()); return im.resize((im.width * k, im.height * k), Image.NEAREST)
def page(men, out):
    f = ImageFont.truetype("arialbd.ttf", 17); S = Image.new("RGB", (5 * 384, 5 * 236), (40, 74, 40)); d = ImageDraw.Draw(S)
    for i, m in enumerate(men):
        x, y = i % 5 * 384, i // 5 * 236; n, k = m.rsplit("_", 1); q = json.load(open(os.path.join(ROOT, "GameData/Nations/squads", n + ".json"), encoding="utf-8")); P = q if isinstance(q, list) else q["players"]; p = [p for p in P if str(p.get("number")) == k][0]
        d.rectangle((x + 3, y + 3, x + 380, y + 232), fill=(58, 104, 58)); c = Image.open(os.path.join(ROOT, "GameData/Portraits", m + ".png")).convert("RGBA"); c = c.crop(c.getbbox()); c.thumbnail((112, 190), Image.LANCZOS); S.paste(c, (x + 8, y + 218 - c.height), c)
        at = x + 126
        for v in ("south/idle_00_f00", "east/walk22_f03", "north/idle_00_f00"):
            im = fig("own_" + m, v, man=m, kit=n); S.paste(im, (at + (84 - im.width) // 2, y + 224 - im.height), im); at += 84
        d.text((x + 10, y + 6), "%s  %s%s" % (p["name"], n.replace("-", " ").title().replace("Usa", "USA"), "  (keeper)" if p["position"] == "GK" else ""), font=f, fill=(255, 255, 255))
    S.save(out); print(out, S.size)
if __name__ == "__main__":
    L = sorted(heads28.MEN); [page(L[a:a + 25], os.path.join(sys.argv[1], "fifty_more_looks_%d.png" % (a // 25 + 1))) for a in (0, 25)]
