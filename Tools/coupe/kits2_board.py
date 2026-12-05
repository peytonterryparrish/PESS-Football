"""v0.17 kits2 approval board: every nation's home, away and keeper kit through a Python replica of the runtime recolour
(kits2.recolour2, the same arithmetic as PFKitParts::RecolourStrip), beside the owner's sheet and crest. No game run.

  python -I Tools/coupe/kits2_board.py OUT_DIR [nation ...]      -> OUT_DIR/<nation>.png, <nation>_run.gif, <nation>_dive.gif
  python -I Tools/coupe/kits2_board.py OUT_DIR --overview        -> OUT_DIR/overview_4x.png
  python -I Tools/coupe/kits2_board.py OUT_DIR --keeper-fix      -> OUT_DIR/keeper_before_after.png
  python -I Tools/coupe/kits2_board.py OUT_DIR --swim            -> stripe swimming measurements (json)"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kits2 as K2
import kit_parts as kp
import kits2_designs as KD
SRC = os.path.join(os.path.dirname(K2.ROOT.rstrip("/\\")), "PESS-Football", "ArtSource", "Owner_1998_2nd")
for cand in (os.path.join(K2.ROOT, "ArtSource", "Owner_1998_2nd"), r"D:/PIXFootball/PESS-Football/ArtSource/Owner_1998_2nd"):
    if os.path.exists(os.path.join(cand, "IMG_2113.PNG")): SRC = cand; break
SHEET = dict(france=2121, brazil=2113, scotland=2114, morocco=2115, norway=2116, italy=2117, chile=2118, cameroon=2119, austria=2120,
             **{"south-africa": 2122, "saudi-arabia": 2123, "south-korea": 2132}, denmark=2124, spain=2126, nigeria=2127, paraguay=2128,
             bulgaria=2129, netherlands=2130, belgium=2131, mexico=2133, germany=2134, yugoslavia=2135, iran=2136, usa=2137,
             england=2138, colombia=2140, romania=2141, tunisia=2142, argentina=2143, croatia=2144, jamaica=2145, japan=2146)
AWAY_SHEET = dict(croatia=2152)
KEEPER_REF = dict(brazil=2215, england=2229, usa=2230, spain=2231, nigeria=2233)
CREST = dict(germany=2156, brazil=2170, france=2171, england=2172, argentina=2173, mexico=2174, japan=2175, croatia=2176,
             netherlands=2177, spain=2178, usa=2179, colombia=2180, jamaica=2183, yugoslavia=2184, iran=2185, scotland=2186,
             morocco=2187, norway=2188, chile=2189, cameroon=2190, austria=2191, denmark=2194, paraguay=2195, bulgaria=2196,
             belgium=2197, romania=2199, tunisia=2200, **{"south-africa": 2181, "saudi-arabia": 2193, "south-korea": 2198})
# Italy and Nigeria have no crest file: the crest on their kit sheet (x0, y0, x1, y1 of the 1024 sheet)
CREST_ON_SHEET = dict(italy=(680, 180, 960, 560), nigeria=(680, 180, 960, 560))
BG = (54, 112, 58, 255)

def font(n):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans.ttf"):
        try: return ImageFont.truetype(f, n)
        except OSError: pass
    return ImageFont.load_default()

_cache = {}
def atlas(role):
    if role not in _cache:
        js, a = K2.load(role); uv = np.array(Image.open(os.path.join(K2.W98, role + "_uv.png")))
        _cache[role] = (js, a, uv)
    return _cache[role]

def key_like(role, *pats):
    js = atlas(role)[0]
    for p in pats:
        for k in js["frames"]:
            if k.startswith(p): return k
    return None

def fig(role, key, nat=None, kind=None, strip=None):
    js, a, uv = atlas(role); x, y, fl, w, h = js["frames"][key][:5]
    c = a[y:y + h, x:x + w]
    if strip is None and nat: strip = K2.strip_of(nat, kind)
    o = K2.recolour2(c, uv[y:y + h, x:x + w], strip) if strip is not None else c.copy()
    if fl > .5: o = o[:, ::-1]
    return o

def crop_tight(o, pad=2):
    ys, xs = np.nonzero(o[..., 3] > 8)
    if not len(ys): return o
    return o[max(0, ys.min() - pad):ys.max() + 1 + pad, max(0, xs.min() - pad):xs.max() + 1 + pad]

def up(o, s): return Image.fromarray(o).resize((o.shape[1] * s, o.shape[0] * s), Image.NEAREST)

def sheet_img(n, size):
    im = Image.open(os.path.join(SRC, "IMG_%d.PNG" % n)).convert("RGB")
    d = ImageDraw.Draw(im); bg = im.getpixel((512, 1012))
    # never the FIFA / France 98 marks: the logo (top left), the title (top right) and the label (bottom right)
    d.rectangle((0, 0, 200, 140), fill=bg); d.rectangle((760, 0, 1024, 130), fill=bg); d.rectangle((820, 900, 1024, 1024), fill=bg)
    return im.resize((size, size), Image.LANCZOS)

def crest_img(nat, size):
    if nat in CREST: im = Image.open(os.path.join(SRC, "IMG_%d.PNG" % CREST[nat])).convert("RGB")
    elif nat in CREST_ON_SHEET: im = Image.open(os.path.join(SRC, "IMG_%d.PNG" % SHEET[nat])).convert("RGB").crop(CREST_ON_SHEET[nat])
    else: return None
    im.thumbnail((size, size), Image.LANCZOS); return im

PLAYER_POSES = [("idle S", ("south/idle_00_f00",)), ("idle N (back)", ("north/idle_00_f00",)), ("run E", ("east/run_00_f04", "east/run")),
                ("run SE", ("south-east/run_00_f04", "south-east/run")), ("shot", ("south-east/shot_00_f05", "south-east/shot")),
                ("header", ("south/header_00_f04", "south/header"))]
KEEPER_POSES = [("keeper", "set front", ("south/gk_set_00_f00",)), ("keeper_back", "set (from behind)", ("north/gk_set_00_f00",)),
                ("keeper", "high dive", ("south/gk_dive_high_10_f06", "south/gk_dive_high")), ("keeper", "low dive", ("south/gk_dive_low_02_f05", "south/gk_dive_low")),
                ("keeper_back", "high dive (behind)", ("north/gk_dive_high_02_f05", "north/gk_dive_high"))]

def kit_row(nat, kind, scale, label):
    """the kit's poses side by side at `scale`, labelled"""
    tiles = []
    if kind == "keeper":
        for role, nm, pats in KEEPER_POSES:
            k = key_like(role, *pats)
            if k: tiles.append((nm, crop_tight(fig(role, k, nat, "keeper"))))
    else:
        for nm, pats in PLAYER_POSES:
            k = key_like("player", *pats)
            if k: tiles.append((nm, crop_tight(fig("player", k, nat, kind))))
    H = max(t.shape[0] for _, t in tiles) * scale + 30; Wd = sum(t.shape[1] * scale + 16 for _, t in tiles)
    im = Image.new("RGBA", (Wd, H), BG); d = ImageDraw.Draw(im); x = 0
    for nm, t in tiles:
        im.alpha_composite(up(t, scale), (x, 26 + (H - 26 - t.shape[0] * scale))); d.text((x + 2, 2), nm, fill="white", font=font(16)); x += t.shape[1] * scale + 16
    return im, tiles

def panel(nat, out):
    meta = json.load(open(os.path.join(K2.KITS, "kits2.json")))["nations"][nat]
    W = 1920; im = Image.new("RGBA", (W, 4000), (30, 32, 36, 255)); d = ImageDraw.Draw(im); y = 0
    d.text((12, 8), "%s  -  kits2 approval candidate (Python replica of the runtime recolour; -pfkits2)" % nat.upper(), fill="white", font=font(30)); y = 52
    # row 1: the three strips at 8x and the crest against its dab
    x = 10
    for kd in ("home", "away", "keeper"):
        st = K2.strip_of(nat, kd); im.alpha_composite(up(st, 7), (x, y + 28))
        m = meta[kd]; tag = kd + ("  (DERIVED)" if m.get("derived") else "") + ("  ref " + m["source"] if m.get("source") else "")
        d.text((x, y + 2), tag, fill=(255, 210, 90) if m.get("derived") else "white", font=font(20)); x += 64 * 7 + 14
    cr = crest_img(nat, 230)
    if cr: im.paste(cr, (x + 10, y + 30))
    k = key_like("player", "south/idle_00_f00"); o = fig("player", k, nat, "home")
    js, a, uv = atlas("player"); fx, fy, _, fw, fh = js["frames"][k][:5]
    G = uv[fy:fy + fh, fx:fx + fw]
    ys, xs = np.nonzero(G[..., 2] >> 4 == 1)
    if len(ys):
        t0 = ys.min(); cx = int(xs.mean())
        chest = o[t0:t0 + 14, max(0, cx - 4):cx + 16]
        im.alpha_composite(up(chest, 10), (x + 10, y + 270))
        d.text((x + 10, y + 250), "crest dab on the chest, 10x (left: real crest)", fill="white", font=font(14))
    y += 64 * 7 + 40
    # row 2: owner sheet, away sheet or keeper reference, the kits at 1x (game size)
    x = 10
    for n_, lab in ((SHEET.get(nat), "owner home sheet"), (AWAY_SHEET.get(nat), "owner away sheet"), (KEEPER_REF.get(nat), "owner keeper T-pose")):
        if not n_: continue
        im.paste(sheet_img(n_, 420) if lab != "owner keeper T-pose" else Image.open(os.path.join(SRC, "IMG_%d.PNG" % n_)).convert("RGB").resize((420, 420), Image.LANCZOS), (x, y + 24))
        d.text((x, y + 2), lab + " IMG_%d" % n_, fill="white", font=font(16)); x += 430
    d.text((x, y + 2), "1x (as in the match):", fill="white", font=font(16))
    yy = y + 26
    for kd in ("home", "away", "keeper"):
        r, _ = kit_row(nat, kd, 1, kd); im.alpha_composite(r, (x, yy)); yy += r.height + 6
    notes = [m.get("note", "") for m in meta.values() if m.get("note")]
    for i, nt in enumerate(notes): d.text((x, yy + 6 + i * 20), nt[:110], fill=(255, 210, 90), font=font(15))
    y += 450
    # rows 3-5: the kits at 4x
    for kd in ("home", "away", "keeper"):
        r, _ = kit_row(nat, kd, 4, kd)
        if r.width > W - 20: r = r.resize((W - 20, int(r.height * (W - 20) / r.width)), Image.NEAREST)
        d.text((10, y + 2), kd.upper() + " 4x", fill="white", font=font(20)); im.alpha_composite(r, (10, y + 28)); y += r.height + 36
    # boots and gloves close-up against France (they must be the same pixels)
    d.text((10, y + 2), "boots and gloves: France (as drawn) | %s, 6x - identical by construction (checked in kits2.py check)" % nat, fill="white", font=font(18))
    k = key_like("keeper", "south/gk_set_00_f00"); f0 = fig("keeper", k); f1 = fig("keeper", k, nat, "keeper")
    h = f0.shape[0]; x = 10
    for part in (f0[h - 16:], f1[h - 16:], f0[h // 2 - 12:h // 2 + 14], f1[h // 2 - 12:h // 2 + 14]):
        t = up(part, 6); im.alpha_composite(t, (x, y + 30)); x += t.width + 20
    y += 30 + 26 * 6 + 20
    im = im.crop((0, 0, W, y))
    im.convert("RGB").save(os.path.join(out, "%s.png" % nat), optimize=True)
    gifs(nat, out)
    return im

def gif(frames, path, scale=4, dt=80):
    tiles = [crop_tight(f, 0) for f in frames]
    H = max(f.shape[0] for f in frames); Wd = max(f.shape[1] for f in frames)
    ims = []
    for f in frames:
        c = Image.new("RGBA", (Wd, H), BG); c.alpha_composite(Image.fromarray(f), (0, 0)); ims.append(c.convert("RGB").resize((Wd * scale, H * scale), Image.NEAREST))
    ims[0].save(path, save_all=True, append_images=ims[1:], duration=dt, loop=0)

def take_frames(role, prefix):
    js = atlas(role)[0]; ks = sorted(k for k in js["frames"] if k.startswith(prefix + "_f"))
    return ks

def gifs(nat, out):
    for nm, role, kd, pref in (("run", "player", "home", "east/run_00"), ("dive", "keeper", "keeper", "south/gk_dive_high_10")):
        ks = take_frames(role, pref)[:12]
        if not ks: continue
        fr = [np.concatenate([fig(role, k, nat, kd), fig(role, k, "brazil" if False else nat, "away" if role == "player" else kd)], 1) if role == "player" else fig(role, k, nat, kd) for k in ks]
        gif(fr, os.path.join(out, "%s_%s.gif" % (nat, nm)))

def overview(out, nats):
    s = 4; cells = []
    for nat in nats:
        for kd in ("home", "away", "keeper"):
            role, k = ("keeper", key_like("keeper", "south/gk_set_00_f00")) if kd == "keeper" else ("player", key_like("player", "south/idle_00_f00"))
            cells.append((nat, kd, crop_tight(fig(role, k, nat, kd))))
    cw = max(c[2].shape[1] for c in cells) * s + 10; ch = max(c[2].shape[0] for c in cells) * s + 34
    cols = 12; rows = (len(cells) + cols - 1) // cols
    im = Image.new("RGBA", (cw * cols, ch * rows), BG); d = ImageDraw.Draw(im)
    meta = json.load(open(os.path.join(K2.KITS, "kits2.json")))["nations"]
    for i, (nat, kd, t) in enumerate(cells):
        x, y = (i % cols) * cw, (i // cols) * ch
        im.alpha_composite(up(t, s), (x + 5, y + 30)); der = meta[nat][kd].get("derived")
        d.text((x + 4, y + 4), "%s %s%s" % (nat[:11], kd, "*" if der else ""), fill=(255, 210, 90) if der else "white", font=font(15))
    im.convert("RGB").save(os.path.join(out, "overview_4x.png"), optimize=True)

def old_keeper(c, nat):
    """the keeper as the game draws him now: the per-colour kitmaps.json path with the head mask (PFSprites.cpp 89-104)"""
    km = json.load(open(os.path.join(K2.W98, "kitmaps.json")))[nat]["keeper"]
    keys = np.array([K2.kp_hex(k) for k in km]) if hasattr(K2, "kp_hex") else np.array([[int(k[i:i + 2], 16) for i in (0, 2, 4)] for k in km])
    vals = np.array([[int(v[i:i + 2], 16) for i in (0, 2, 4)] for v in km.values()])
    out = c.copy(); rgb = c[..., :3].astype(int)
    h, l, ch = kp.hlc(c); h2 = np.where(h < 0, h + 360, h)
    skin = (ch > .1) & (l < .8) & (h2 >= 12) & (h2 <= 45)
    d = np.abs(rgb[..., None, :] - keys[None, None]).sum(-1); bi = d.argmin(-1); bd = d.min(-1)
    mv = (bd < 41) & ~skin & (c[..., 3] > 0)
    o = np.clip(rgb + (vals - keys)[bi], 0, 255)
    out[..., :3] = np.where(mv[..., None], o, rgb).astype(np.uint8)
    return out, mv

def keeper_fix(out, nats=("brazil", "england", "mexico", "usa", "germany", "argentina")):
    js, a, uv = atlas("keeper"); hd = K2.head_mask("keeper", a, kp.rects_of(js))
    keys = [key_like("keeper", "south/gk_set_00_f00"), key_like("keeper", "south/gk_dive_high_10_f06", "south/gk_dive_high"),
            key_like("keeper", "south/gk_dive_low_02_f05", "south/gk_dive_low"), key_like("keeper", "east/run")]
    s = 4; rows = []
    have = set(f[:-4].rpartition("_")[0] for f in os.listdir(K2.KITS) if f.endswith("_keeper.png"))
    for nat in nats:
        tiles = []
        for k in keys:
            x, y, fl, w, h = js["frames"][k][:5]; c = a[y:y + h, x:x + w]
            o, mv = old_keeper(c, nat); o[hd[y:y + h, x:x + w]] = c[hd[y:y + h, x:x + w]]
            n = K2.recolour2(c, uv[y:y + h, x:x + w], K2.strip_of(nat, "keeper")) if nat in have else None
            tiles.append((crop_tight(np.concatenate([o, n if n is not None else c], 1))))
        rows.append((nat, tiles))
    cw = max(sum(t.shape[1] * s + 20 for t in ts) for _, ts in rows); ch = max(max(t.shape[0] for t in ts) for _, ts in rows) * s + 30
    im = Image.new("RGBA", (min(cw, 1920), ch * len(rows) + 40), BG); d = ImageDraw.Draw(im)
    d.text((8, 6), "KEEPER: each pair is NOW (per-colour kitmaps: speckle, boots recoloured) | KITS2 (part + UV map: boots and gloves as drawn)", fill="white", font=font(20))
    for r, (nat, ts) in enumerate(rows):
        x = 8; y = 40 + r * ch; d.text((x, y), nat, fill="white", font=font(18))
        for t in ts:
            u = up(t, s)
            if x + u.width > im.width: break
            im.alpha_composite(u, (x, y + 24)); x += u.width + 20
    im.convert("RGB").save(os.path.join(out, "keeper_before_after.png"), optimize=True)

def swim(out, nats=("argentina", "croatia", "usa")):
    """stripe swimming: through each run/walk/idle take, how far the stripes move against the body outline from one
    frame to the next. Per frame, at the chest row, every stripe edge's offset from the torso's left edge; the median
    shift between consecutive frames (px), and the share of frame pairs over 1 px"""
    js, a, uv = atlas("player"); res = {}
    takes = {}
    for k in js["frames"]:
        d_, pose = k.split("/", 1); tk = pose.rsplit("_f", 1)[0]
        if any(pose.startswith(p) for p in ("run_", "walk_", "jog_", "sprint_", "idle_", "dribble_", "shot_", "header_")): takes.setdefault((d_, tk), []).append(k)
    for nat in nats:
        st = K2.strip_of(nat, "home"); shifts = []
        for (d_, tk), ks in takes.items():
            ks = sorted(ks); prev = None
            for k in ks:
                x, y, fl, w, h = js["frames"][k][:5]; u = uv[y:y + h, x:x + w]; G = u[..., 2] >> 4
                rows = np.nonzero((G == 1).any(1))[0]
                if len(rows) < 8: prev = None; continue
                r0 = rows[0] + int(.45 * (rows[-1] - rows[0]))
                cols = np.nonzero(G[r0] == 1)[0]
                col, _ = K2.strip_sample(u[r0:r0 + 1, cols[0]:cols[-1] + 1], st)
                q = (col[0] @ np.array([1, 1000, 1000000.])).astype(np.int64)
                edges = np.nonzero(q[1:] != q[:-1])[0] + 1
                cur = (cols[0], cols[-1], edges)
                if prev is not None and len(edges) and len(prev[2]) == len(edges):
                    shifts.append(float(np.median(np.abs(edges - prev[2]))))
                prev = cur
        sh = np.array(shifts) if shifts else np.zeros(1)
        res[nat] = dict(pairs=len(shifts), median_px=float(np.median(sh)), mean_px=round(float(sh.mean()), 3), over_1px=round(float((sh > 1).mean()), 3),
                        over_2px=round(float((sh > 2).mean()), 3))
        print("swim", nat, res[nat])
    json.dump(res, open(os.path.join(out, "swim.json"), "w"), indent=1)
    return res

if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); args = sys.argv[2:]
    nats = [x for x in args if not x.startswith("--")] or sorted(json.load(open(os.path.join(K2.KITS, "kits2.json")))["nations"])
    if "--overview" in args: overview(out, nats)
    elif "--keeper-fix" in args: keeper_fix(out)
    elif "--swim" in args: swim(out, nats)
    else:
        for n in nats: panel(n, out); print("panel", n)
