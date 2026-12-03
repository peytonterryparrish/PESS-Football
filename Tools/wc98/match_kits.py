"""World Cup 98 project: one outfield player and one keeper per nation from the owner's sprites
(ArtSource/WC98/incoming), all 32 pairs with the same man: same head, hair, skin, silhouette and placement.
 - exact duplicate files are dropped; where two versions exist the corrected one is used (exact-italy-head, matching-crest)
 - the background is cut with one shared silhouette per role (the pose is identical in every file)
 - head, hair and skin come from the Italy sprite
  python Tools/wc98/match_kits.py   -> ArtSource/WC98/nations/<nation>/{player,keeper}.png + manifest.json"""
import os, glob, json, hashlib
import numpy as np
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC, DST = os.path.join(ROOT, "ArtSource", "WC98", "incoming"), os.path.join(ROOT, "ArtSource", "WC98", "nations")
NATIONS = ("argentina austria belgium brazil bulgaria cameroon chile colombia croatia denmark england france germany iran italy "
           "jamaica japan mexico morocco netherlands nigeria norway paraguay romania saudi-arabia scotland south-africa "
           "south-korea spain tunisia usa yugoslavia").split()
PREFER = ("exact-italy-head", "matching-crest", "matching-flag-crest", "fixed-crest")

def choose():
    seen, out = set(), {n: {"player": [], "keeper": []} for n in NATIONS}
    for f in sorted(glob.glob(os.path.join(SRC, "**", "*.png"), recursive=True)):
        h = hashlib.md5(open(f, "rb").read()).hexdigest()
        if h in seen: continue
        seen.add(h); b = os.path.basename(f).replace("_", "-"); n = next(x for x in NATIONS if b.startswith(x))
        out[n]["keeper" if "-gk" in b else "player"].append(f)
    return {n: {k: sorted(v, key=lambda f: not any(p in f for p in PREFER)) for k, v in d.items()} for n, d in out.items()}

def load(f): return np.array(Image.open(f).convert("RGBA")).astype(int)
def lit(a): return (a[..., 3] > 128) & (a[..., :3].max(2) > 26)
def shift(a, dx, dy):
    b = np.zeros_like(a); H, W = a.shape[:2]
    b[max(0, dy):H + min(0, dy), max(0, dx):W + min(0, dx)] = a[max(0, -dy):H + min(0, -dy), max(0, -dx):W + min(0, -dx)]
    return b
def align(a, ref):
    """integer shift that best overlays this sprite's lit pixels on the reference's"""
    m = lit(a).astype(np.int32); best = None
    for step, span in ((4, 16), (1, 4)):
        cx, cy = best[1:] if best else (0, 0)
        for dx in range(cx - span, cx + span + 1, step):
            for dy in range(cy - span, cy + span + 1, step):
                s = int((shift(m, dx, dy)[::3, ::3] * ref[::3, ::3]).sum())
                if best is None or s > best[0]: best = (s, dx, dy)
    return best[1:]
def dilate(m, n=1):
    for _ in range(n):
        q = m.copy(); q[1:] |= m[:-1]; q[:-1] |= m[1:]; q[:, 1:] |= m[:, :-1]; q[:, :-1] |= m[:, 1:]; m = q
    return m
def fill(m):
    """fill holes: everything not reachable from the border"""
    from collections import deque
    H, W = m.shape; out = np.zeros_like(m); dq = deque([(0, 0)]); out[0, 0] = True
    while dq:
        y, x = dq.popleft()
        for yy, xx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
            if 0 <= yy < H and 0 <= xx < W and not out[yy, xx] and not m[yy, xx]: out[yy, xx] = True; dq.append((yy, xx))
    return ~out
def lum(c): return .3 * c[..., 0] + .59 * c[..., 1] + .11 * c[..., 2]

def main():
    ch = choose(); man = {}
    for role in ("player", "keeper"):
        ref = lit(load(ch["italy"][role][0])).astype(np.int32); A = {}
        for n in NATIONS:
            a = load(ch[n][role][0]); dx, dy = align(a, ref); A[n] = shift(a, dx, dy); man.setdefault(n, {})[role] = dict(
                file=os.path.relpath(ch[n][role][0], SRC).replace("\\", "/"), shift=[dx, dy], other_versions=[os.path.basename(x) for x in ch[n][role][1:]])
        if role == "player":        # the files that already have no background give the exact outline
            cut = [a[..., 3] > 128 for n, a in A.items() if "nobg" in man[n][role]["file"]]
            S = SP = fill(np.mean(cut, 0) > .5)
        else:                       # black shorts and boots are lost against black: below the shirt it is the same body
            S = dilate(fill(np.mean([lit(a) for a in A.values()], 0) > .4), 2); S[385:] |= SP[385:]
        italy = A["italy"]
        for n, a in A.items():
            a = a.copy()
            if role == "player":
                top = 168                                   # everything above the collar is Italy's head
                a[:top, 400:624] = italy[:top, 400:624]
                r, g, b = a[..., 0], a[..., 1], a[..., 2]; ir, ig, ib = italy[..., 0], italy[..., 1], italy[..., 2]
                hair = np.zeros(S.shape, bool); hair[top:215, 440:584] = True
                grey = hair & (np.abs(r - b) < 14) & (np.abs(r - g) < 14) & (lum(a) < 70)
                ihair = (ir > ig) & (ig >= ib) & (lum(italy) < 110)
                a[grey & ihair] = italy[grey & ihair]       # black mullet ends beside the collar
                if n == "jamaica":                          # skin: match its tones to Italy's, shade for shade
                    R = np.zeros(S.shape, bool); R[top:260, 440:584] = True; R[170:300, :282] = True; R[170:300, 742:] = True; R[608:712] = True
                    def skin(q): return R & S & (q[..., 0] > q[..., 1] * 1.25) & (q[..., 1] >= q[..., 2]) & (q[..., 0] > 40) & (q[..., 1] < q[..., 0] * .8)
                    sj, si = skin(a), skin(italy); lj = lum(a)[sj]; o = np.argsort(np.argsort(lj)) / max(1, len(lj) - 1)
                    pi = italy[si]; pi = pi[np.argsort(lum(pi))]; a[sj] = pi[(o * (len(pi) - 1)).astype(int)]
            else: a[:150, 400:624] = italy[:150, 400:624]
            a[..., 3] = np.where(S, 255, 0); a[~S] = 0
            d = os.path.join(DST, n); os.makedirs(d, exist_ok=True); Image.fromarray(a.astype(np.uint8)).save(os.path.join(d, role + ".png"))
    json.dump(man, open(os.path.join(DST, "manifest.json"), "w"), indent=1)
    print({n: [man[n][r]["shift"] for r in ("player", "keeper")] for n in NATIONS})
if __name__ == "__main__": main()
