"""v0.17 heads: the uniqueness report (owner: "distinctive heads only on their one player").

  python -I Tools/coupe/heads_unique.py OUT_DIR      -> OUT_DIR/heads_unique.png + heads_unique.json

Every distinctive head and who wears it, read from what the game reads (GameData/Sprites/W98A/heads_players.json), with
the man's portrait beside the head's front drawing; and the game's fallback for a picture that is not in the table (an
edited squad) replayed for every nation and 200 names: it must only ever give a basic head (PFHeads::HeadOf).
"""
import os, sys, json, zlib
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
from heads_catalogue import HEADS, PICKS, DISTINCT, WHY


def fallback(players, basic, nation, name):
    """PFHeads::HeadOf for a picture not in the table: a squad mate wearing a basic head, by the name's CRC32"""
    ids = sorted(p for p in players if p.startswith(nation + "_") and players[p] in basic)
    if not ids: return "mullet"
    return players[ids[(zlib.crc32(name.encode("utf-16-le")) & 0xffffffff) % len(ids)]]


def main(out):
    os.makedirs(out, exist_ok=True)
    hp = json.load(open(os.path.join(ROOT, "GameData", "Sprites", "W98A", "heads_players.json")))
    players, basic = hp["players"], set(hp["basic"])
    wear = {}
    for p, h in players.items():
        if h not in basic: wear.setdefault(h, []).append(p)
    nations = sorted({p.rsplit("_", 1)[0] for p in players})
    fb = {}
    for n in nations:
        for k in range(200):
            h = fallback(players, basic, n, "Edited Man %d" % k)
            fb[h] = fb.get(h, 0) + 1
    rep = {"distinctive": {h: sorted(v) for h, v in sorted(wear.items())},
           "shared": {h: v for h, v in wear.items() if len(v) != 1},
           "fallback_heads": fb, "fallback_distinctive": sum(c for h, c in fb.items() if h not in basic),
           "basic": sorted(basic), "flat_top_worn": [p for p, h in players.items() if h == "flat_top"]}
    json.dump(rep, open(os.path.join(out, "heads_unique.json"), "w"), indent=1)
    # the sheet: portrait | head front drawing, one cell per distinctive head
    items = sorted(wear.items(), key=lambda kv: kv[1][0])
    cw, chh, cols = 300, 190, 6
    S = Image.new("RGB", (cols * cw, 40 + (len(items) + cols - 1) // cols * chh), (24, 24, 28)); d = ImageDraw.Draw(S)
    d.text((8, 8), "Distinctive heads: %d, each worn by exactly one man (%d shared). Fallback for edited pictures: %d of %d picks distinctive. Flat-top worn by: %s"
           % (len(wear), len(rep["shared"]), rep["fallback_distinctive"], len(nations) * 200, rep["flat_top_worn"] or "nobody"), fill=(255, 255, 120))
    for i, (h, ps) in enumerate(items):
        X, Y = (i % cols) * cw, 40 + (i // cols) * chh
        por = Image.open(os.path.join(ROOT, "GameData", "Portraits", ps[0] + ".png")).convert("RGB").crop((20, 0, 260, 300)).resize((128, 160))
        S.paste(por, (X + 4, Y + 4))
        fig = Image.open(os.path.join(ROOT, "ArtWork", "heads", h, "rot_s%d_south.png" % PICKS[h])).convert("RGBA").crop((88, 30, 168, 150)).resize((107, 160), Image.NEAREST)
        bg = Image.new("RGBA", fig.size, (58, 104, 58, 255)); bg.alpha_composite(fig); S.paste(bg.convert("RGB"), (X + 136, Y + 4))
        d.text((X + 4, Y + 168), "%s: %s" % (", ".join(ps), h), fill=(255, 255, 255))
    S.save(os.path.join(out, "heads_unique.png"))
    print("distinctive %d, shared %d, fallback distinctive %d" % (len(wear), len(rep["shared"]), rep["fallback_distinctive"]))
    return rep


if __name__ == "__main__":
    main(sys.argv[1])
