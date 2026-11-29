"""v0.10.3b: template-red (sock key) and magenta (trim key) pixels where no sock is: on the shirt, the thighs, the face.
In a club kit they turn into kit-coloured patches (white Leeds kit: salmon patches on the shirt side and thigh).
  python Tools/pixellab/redkey_v103b.py scan [body]       # counts per take
  python Tools/pixellab/redkey_v103b.py fix body/dir/anim ...   # recolour them to the nearest non-key neighbour colour
Sock zone: below 62% of the figure height (the knee) in upright frames; anything lower than the knee keeps its red."""
import os, sys, glob, json, shutil
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "pipeline"))
import kit
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW12 = os.path.join(ROOT, "ArtWork", "raw_12"); BAK = os.path.join(ROOT, "ArtWork", "audit_v103b", "backup_redkey")
kit.WIDE = True

UPRIGHT = ("walk", "run", "sprint", "dribble", "idle", "jockey", "turn", "stop", "celebrate")

def pink(c): return c[0] > 160 and 50 < c[1] < 135 and c[2] >= c[1] - 5 and c[0] - c[1] > 65

def bad_pixels(im, body, anim="walk"):
    px = im.load(); bb = im.getbbox()
    if not bb: return []
    h = bb[3] - bb[1]; out = []
    for y in range(bb[1], bb[3]):
        for x in range(bb[0], bb[2]):
            c = px[x, y]
            if c[3] < 128: continue
            r = kit.kit_region(c[:3])
            if r == "trim" and body == "N01": out.append((x, y))
            elif r == "socks" and y < bb[1] + 0.55 * h and anim.startswith(UPRIGHT): out.append((x, y))
            elif body == "N01" and r is None and pink(c): out.append((x, y))
    return out

def scan(body):
    res = []
    for td in sorted(glob.glob(os.path.join(RAW12, body, "*", "*"))):
        fs = sorted(glob.glob(os.path.join(td, "f*.png")))
        n = [len(bad_pixels(Image.open(f).convert("RGBA"), body, os.path.basename(td))) for f in fs]
        if n and max(n) >= 3: res.append((max(n), sum(n), os.path.relpath(td, RAW12).replace(os.sep, "/")))
    res.sort(reverse=True)
    for r in res: print("%3d %4d %s" % r)

def fix_frame(f, body):
    im = Image.open(f).convert("RGBA"); px = im.load(); bad = set(bad_pixels(im, body, os.path.basename(os.path.dirname(f))))
    if not bad: return 0
    b = os.path.join(BAK, os.path.relpath(f, RAW12))
    if not os.path.exists(b): os.makedirs(os.path.dirname(b), exist_ok=True); shutil.copy(f, b)
    for _ in range(4):
        left = set()
        for (x, y) in bad:
            nb = [px[x + dx, y + dy] for dx in (-1, 0, 1) for dy in (-1, 0, 1) if (dx or dy) and 0 <= x + dx < im.width and 0 <= y + dy < im.height
                  and (x + dx, y + dy) not in bad and px[x + dx, y + dy][3] >= 128]
            if not nb: left.add((x, y)); continue
            # the most common neighbour colour (skin next to a thigh patch, blue next to a shirt patch)
            c = max(set(nb), key=nb.count); px[x, y] = c
        bad = left
        if not bad: break
    im.save(f); return 1

if __name__ == "__main__":
    if sys.argv[1] == "scan": scan(sys.argv[2] if len(sys.argv) > 2 else "N01")
    else:
        ts = sys.argv[2:]
        if ts == ["all"]: ts = [os.path.relpath(t, RAW12).replace(os.sep, "/") for t in sorted(glob.glob(os.path.join(RAW12, "N01", "*", "*"))) if glob.glob(os.path.join(t, "f*.png"))]
        for t in ts:
            body = t.split("/")[0]
            n = sum(fix_frame(f, body) for f in sorted(glob.glob(os.path.join(RAW12, t, "f*.png"))))
            print(t, n, "frames recoloured")
