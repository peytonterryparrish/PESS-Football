"""v0.17 heads (-pfheads): the head types and which portrait wears which.

  python -I Tools/coupe/heads_catalogue.py build      -> GameData/Sprites/W98A/heads_players.json + ArtWork/heads/catalogue.json

Owner (2026-12-05): "highlight how many portraits have very unique hairs, and we need to create a model for each of them.
And then as many players as we can keep the same and basic, so we don't have to draw so much, the better."

- BASIC heads are shared: drawn once in a neutral dark brown, and every man wearing one gets his own hair colour and skin
  tone from his portrait through the looks ramps (looks.json, -pflooks). "mullet" is the drawn France head itself (no new
  art): men with medium-length, wavy hair keep it.
- DISTINCT heads are one per portrait whose hair stands out (afros, dyed colours, ponytails, dreads, long braids, headbands,
  bleached spikes...). Their hair keeps its drawn colour ("own"); the skin still takes his ramp.
Basic heads are given by a reading of the portrait (heads_catalogue.classify: how high the hair stands, how much skin
shows on top, how far the hair falls at the sides, how rough its outline is) with hand fixes (FIX) from the contact sheets.
"""
import os, sys, json
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
PORTRAITS = os.path.join(ROOT, "GameData", "Portraits")

B = "short neat dark brown hair, "
HEADS = {
    # ---- basic (shared, recoloured per man) ----------------------------------------------------------------------------
    "mullet": dict(basic=True, words=None, note="the drawn France head (medium wavy hair, longer at the back)"),
    "short": dict(basic=True, words="short neat dark brown hair cut close at the sides, ears showing, tidy short haircut", grow=(2, 2, 2, 2)),
    "crop": dict(basic=True, words="very short dark brown buzz cut, hair shaved close to the scalp all over, the head's round shape showing", grow=(2, 2, 2, 2)),
    "bald": dict(basic=True, words="completely bald shaved head, smooth bare scalp with a highlight on top, no hair at all", grow=(2, 2, 2, 2)),
    "curly": dict(basic=True, words="short thick curly dark brown hair, a full rounded mop of tight curls on top, sides short", grow=(4, 5, 4, 2)),
    "spiky": dict(basic=True, words="short dark brown hair gelled up into sharp spikes on top, sides short", grow=(3, 6, 3, 2)),
    "long": dict(basic=True, words="long straight dark brown hair parted in the middle, falling past the ears down to the shoulders", grow=(6, 3, 6, 10)),
    "long_curly": dict(basic=True, words="long voluminous curly dark brown hair, a big mane of curls down to the shoulders", grow=(8, 6, 8, 10)),
    "cornrows": dict(basic=True, words="dark brown hair braided in tight cornrows running straight back over the scalp, short braids at the back of the neck", grow=(2, 2, 2, 4)),
    # ---- distinctive (one per portrait, own hair colour) ----------------------------------------------------------------
    "afro_blond_big": dict(words="huge round voluminous curly blond afro hair, a very big golden-yellow afro much wider than his head, thick dark moustache", grow=(12, 14, 12, 0)),
    "green_ponytails": dict(words="shaved bald on top of the head, two bright green dyed ponytails tied at each side of the head hanging down to the shoulders", grow=(8, 4, 8, 8)),
    "blond_spike_mane": dict(words="big mane of pale blond hair standing out in pointed spikes all around the head like a lion's mane, wider than his head, empty transparent background between the spikes", grow=(9, 9, 9, 4)),
    "ginger_mane": dict(words="long wild curly bright orange ginger hair down to the shoulders and a full bushy orange ginger beard", grow=(8, 6, 8, 10), skin=False),
    "dreads_headband": dict(words="very long black dreadlocks down past the shoulders held back by a thin brown headband across the forehead, small black goatee", grow=(9, 6, 9, 12)),
    "dreads_long": dict(words="very long thin black dreadlocks hanging down all around the head past the shoulders", grow=(9, 6, 9, 12)),
    "afro_big": dict(words="very big round dark brown afro hair, a huge curly afro much wider than his head", grow=(12, 14, 12, 0)),
    "afro_round": dict(words="big rounded black afro hair, thick and curly, wider than his head", grow=(9, 10, 9, 0)),
    "afro_medium": dict(words="medium rounded black afro hair, thick tight curls standing up and out", grow=(7, 8, 7, 0)),
    "afro_wide": dict(words="very wide bushy black afro hair, a big soft round afro", grow=(12, 12, 12, 0)),
    "high_top": dict(words="black high-top fade haircut, hair standing up tall and flat on top, sides shaved short", grow=(3, 9, 3, 0)),
    "red_spiky": dict(words="bright red dyed hair, short and spiky, standing up in thick tufts", grow=(4, 7, 4, 2)),
    "white_spiky": dict(words="bleached platinum white hair, short and spiky, standing up in sharp spikes", grow=(4, 8, 4, 2)),
    "bleached_quiff": dict(words="bleached bright yellow blond hair, short with a spiky swept-up front", grow=(4, 7, 4, 2)),
    "frosted_spiky": dict(words="short spiky hair with frosted blond tips over darker roots, spikes standing up", grow=(4, 7, 4, 2)),
    "bleached_top": dict(words="short hair dyed bleached yellow blond on top, dark at the sides, a bright blond cap of hair", grow=(3, 4, 3, 2)),
    "bleached_crop": dict(words="very short buzz cut dyed bleached yellow blond", grow=(2, 3, 2, 2)),
    "long_headband": dict(words="long wavy dark brown hair down to the shoulders held back by a thin black headband, full dark beard", grow=(7, 4, 7, 10)),
    "curly_headband": dict(words="long curly black hair down to the shoulders held back by a thin dark headband across the forehead", grow=(8, 5, 8, 10)),
    "curly_headband_blue": dict(words="long curly black hair down to the shoulders held back by a thin blue headband across the forehead", grow=(8, 5, 8, 10)),
    "twists": dict(words="black twisted dreadlocks of medium length sticking out in all directions, spiky twists", grow=(8, 8, 8, 4)),
    "twists_short": dict(words="short black twists sticking out all over the head, a bushy short dreadlock style, black goatee", grow=(6, 6, 6, 2)),
    "braids_long_a": dict(words="long black braids pulled back, falling down behind the shoulders, small beard", grow=(7, 3, 7, 12)),
    "braids_long_b": dict(words="shoulder-length thin black braids hanging down at the sides and back", grow=(7, 3, 7, 12)),
    "braids_long_c": dict(words="long thin black braids hanging down all around to the shoulders", grow=(7, 4, 7, 12)),
    "dreads_shoulder": dict(words="thick black dreadlocks down to the shoulders, bushy and full", grow=(8, 6, 8, 10)),
    "blond_curtains": dict(words="blond hair parted in the middle in long curtains falling to the cheeks, light golden blond", grow=(5, 3, 5, 4)),
    "bleached_mullet": dict(words="bleached golden blond spiky mullet, short spiky on top and long at the back of the neck", grow=(5, 6, 5, 8)),
    "cornrows_beads": dict(words="dark cornrow braids running straight back over the scalp with small yellow beads on the braids", grow=(3, 3, 3, 4)),
    "plum_twists": dict(words="short dark plum purple dyed twists all over the head", grow=(4, 5, 4, 2)),
    "afro_long": dict(words="very big bushy black afro hair that is long and wide, falling to the jaw at the sides", grow=(12, 12, 12, 4)),
    # v0.17 owner (heads board): "England's first keeper gets a long ponytail" (his portrait: black hair combed straight back,
    # a ponytail falling over his shoulder, a thick moustache)
    "ponytail_long": dict(words="black hair combed straight back flat against the head, tied into one long black ponytail that hangs down behind his neck and falls over his right shoulder, thick black moustache", grow=(7, 3, 9, 14)),
}
for k, v in HEADS.items(): v.setdefault("basic", False); v.setdefault("own", not v["basic"])
# light hair (blond, orange, red) sits near the skin ramp: only colours within 28 of it are his skin there (else 45)
for k in ("afro_blond_big", "blond_spike_mane", "bleached_quiff", "bleached_top", "bleached_crop", "blond_curtains", "bleached_mullet",
          "frosted_spiky", "red_spiky"): HEADS[k]["skin_th"] = 28

# v0.17 heads board fixes: flat_top dropped (owner: no; nigeria_10 wears the short head); afro_wide unworn (it was given to
# south-africa_17, whose portrait is a short crop: he wears the crop head; the big afro of that squad is south-africa_18's
# afro_long); the bleached crop is south-africa_21's alone (south-africa_20 has cornrows)
# the PixelLab drawing picked per head (heads_draw.py: rot_s<seed>_<dir>.png), from the front-drawing sheets; a head with no
# pick is not in the heads atlas (its men fall back to the closest basic head, BACKUP)
PICKS = {
    "short": 2, "crop": 2, "bald": 2, "curly": 2, "spiky": 1, "long": 1, "long_curly": 1, "cornrows": 1,
    "afro_blond_big": 13, "green_ponytails": 1, "ginger_mane": 1, "dreads_headband": 1, "afro_big": 2, "afro_round": 1,
    "blond_spike_mane": 3, "dreads_long": 1, "afro_medium": 2, "high_top": 1, "red_spiky": 1,
    "white_spiky": 2, "bleached_quiff": 1, "frosted_spiky": 1, "bleached_top": 2, "bleached_crop": 1, "long_headband": 1,
    "curly_headband": 1, "curly_headband_blue": 1, "twists": 2, "twists_short": 2, "braids_long_a": 2, "braids_long_b": 1,
    "braids_long_c": 1, "dreads_shoulder": 1, "blond_curtains": 1, "bleached_mullet": 1,
    "cornrows_beads": 2, "plum_twists": 1, "afro_long": 2, "ponytail_long": 2,
}
BACKUP = {"afro_blond_big": "curly", "afro_big": "curly", "afro_round": "curly", "afro_medium": "curly", "afro_wide": "curly", "afro_long": "curly",
          "green_ponytails": "bald", "blond_spike_mane": "long_curly", "ginger_mane": "long_curly", "dreads_headband": "long", "dreads_long": "long",
          "dreads_shoulder": "long", "braids_long_a": "cornrows", "braids_long_b": "cornrows", "braids_long_c": "cornrows", "cornrows_beads": "cornrows",
          "long_headband": "long", "curly_headband": "long_curly", "curly_headband_blue": "long_curly", "twists": "curly", "twists_short": "curly",
          "plum_twists": "curly", "high_top": "crop", "ponytail_long": "long", "red_spiky": "spiky", "white_spiky": "spiky", "bleached_quiff": "spiky",
          "frosted_spiky": "spiky", "bleached_top": "short", "bleached_crop": "crop", "blond_curtains": "long", "bleached_mullet": "mullet"}

DISTINCT = {
    "colombia_8": "afro_blond_big", "nigeria_2": "green_ponytails", "mexico_10": "blond_spike_mane", "usa_2": "ginger_mane",
    "usa_7": "dreads_headband", "france_7": "dreads_long", "morocco_9": "afro_big", "nigeria_21": "afro_round",
    "cameroon_16": "afro_medium", "colombia_9": "high_top",
    "chile_2": "red_spiky", "norway_6": "white_spiky", "denmark_1": "bleached_quiff", "mexico_6": "frosted_spiky",
    "south-africa_11": "bleached_top", "south-africa_21": "bleached_crop", "norway_2": "long_headband", "paraguay_9": "curly_headband",
    "paraguay_16": "curly_headband_blue", "cameroon_6": "twists", "south-africa_2": "twists_short", "netherlands_6": "braids_long_a",
    "netherlands_9": "braids_long_b", "netherlands_16": "braids_long_c", "jamaica_8": "dreads_shoulder", "england_7": "blond_curtains",
    "south-korea_1": "bleached_mullet", "cameroon_9": "cornrows_beads", "nigeria_22": "plum_twists", "south-africa_18": "afro_long",
    "england_1": "ponytail_long",
}
WHY = {
    "colombia_8": "big blond afro (the playmaker)", "nigeria_2": "green ponytails", "mexico_10": "huge blond spiked mane", "usa_2": "long ginger mane and beard",
    "usa_7": "dreadlocks and headband", "france_7": "long dreadlocks", "morocco_9": "big afro", "nigeria_21": "afro", "cameroon_16": "afro",
    "colombia_9": "high-top fade", "chile_2": "red dyed spikes",
    "norway_6": "bleached white spikes", "denmark_1": "bleached quiff", "mexico_6": "frosted tips", "south-africa_11": "bleached blond top",
    "south-africa_21": "bleached crop", "norway_2": "long hair, headband", "paraguay_9": "curls and headband", "paraguay_16": "curls and blue headband",
    "cameroon_6": "twists", "south-africa_2": "short twists", "netherlands_6": "long braids", "netherlands_9": "long braids",
    "netherlands_16": "long braids", "jamaica_8": "shoulder dreadlocks", "england_7": "blond curtains", "south-korea_1": "bleached mullet",
    "cameroon_9": "cornrows with beads", "nigeria_22": "plum-dyed twists", "south-africa_18": "big long afro",
    "england_1": "long ponytail (the first-choice keeper)",
}
# hand fixes of the basic reading, from the per-class contact sheets (ArtWork/heads/catalogue sheets)
FIX = {}
for _hd, _ids in {
    "long": "argentina_4 argentina_10 austria_2 austria_13 chile_10 chile_11 chile_16 france_15 mexico_1 mexico_2 mexico_5 mexico_13 "
            "mexico_16 paraguay_3 scotland_2 norway_7 usa_6 colombia_2 bulgaria_2",
    "long_curly": "argentina_18 austria_19 colombia_1 colombia_10 colombia_11 colombia_19 morocco_7 spain_2 romania_13 belgium_21 "
                  "england_14 bulgaria_16 yugoslavia_19",
    "curly": "austria_7 austria_10 bulgaria_6 bulgaria_7 chile_6 chile_7 colombia_7 colombia_18 iran_11 iran_20 morocco_12 netherlands_19 "
             "norway_10 romania_10 usa_4 usa_18 croatia_19 croatia_9 cameroon_13 cameroon_15 nigeria_17 nigeria_20 tunisia_1 brazil_9 "
             "yugoslavia_5 netherlands_7",
    "mullet": "spain_18 spain_19 spain_20 denmark_6 germany_17 japan_15 usa_20 belgium_6 belgium_7 brazil_8 croatia_6 denmark_18 england_15 "
              "germany_15 germany_16 germany_19 italy_17 italy_4 italy_6 japan_14 japan_19 japan_6 japan_9 netherlands_5 norway_1 norway_11 "
              "norway_13 norway_14 norway_17 norway_18 norway_19 norway_20 norway_5 norway_9 paraguay_13 romania_18 romania_19 romania_20 "
              "scotland_13 scotland_15 scotland_17 scotland_18 scotland_22 scotland_7 scotland_9 spain_13 spain_5 spain_6 spain_7 usa_8 "
              "yugoslavia_21 yugoslavia_9 spain_10 germany_10 germany_20 germany_3 yugoslavia_16",
    # nigeria_10: the owner said no to the flat-top; his short sides and dark top read as the short head
    "short": "germany_4 denmark_17 england_11 england_19 scotland_8 romania_7 denmark_20 cameroon_19 nigeria_10",
    "crop": "romania_3 argentina_7 spain_4 spain_15 south-africa_4",
    "bald": "usa_12",
    "spiky": "romania_14 romania_2 romania_4 romania_6 spain_1",
    "cornrows": "cameroon_2 cameroon_10 cameroon_20 england_6 jamaica_6 jamaica_9 jamaica_11 jamaica_17 jamaica_20 jamaica_21 "
                "nigeria_3 nigeria_8 nigeria_11 nigeria_15 netherlands_21 south-africa_7 south-africa_20",
}.items():
    for _p in _ids.split(): FIX[_p] = _hd


def features(path):
    from PIL import Image
    sys.path.insert(0, HERE); import kit_parts as kp
    a = np.asarray(Image.open(path).convert("RGBA")).astype(np.float64)
    op = a[..., 3] > 128
    h, l, ch = kp.hlc(a.astype(np.uint8)); h = np.where(h < 0, h + 360, h)
    reg = np.zeros(op.shape, bool); reg[182:218, 98:120] = True; reg[182:218, 160:182] = True
    m = reg & op & (h >= 5) & (h <= 40) & (ch > .15)
    if m.sum() < 30: m = reg & op
    sk = np.median(a[m][:, :3], 0)
    skin = op & (np.abs(a[..., :3] - sk).sum(-1) < 70) & (h >= 3) & (h <= 45)
    hair = op & ~skin; hair[250:] = False; hair[150:250, 98:182] = False
    ys, xs = np.nonzero(op[:250]); top = int(ys.min()) if len(ys) else 250
    r = np.nonzero(op[110])[0]; w110 = int(r.max() - r.min()) if len(r) else 0
    skin_top = float(skin[40:120, 100:180].sum() / max(1, op[40:120, 100:180].sum()))
    cols = (np.arange(280) < 85) | (np.arange(280) > 195)
    side_low = int(hair[230:330].sum() + (op[250:330] & ~skin[250:330] & cols[None]).sum())
    prof = [int(np.argmax(op[:, x])) if op[:, x].any() else 250 for x in range(90, 190)]
    rough = float(np.abs(np.diff(prof)).mean())
    return dict(top=top, w110=w110, hair_top=int(hair[:150].sum()), skin_top=round(skin_top, 3), side_low=side_low, rough=round(rough, 2))


def classify(f):
    """a basic head from the portrait's hair (see the module doc)"""
    if f["skin_top"] > .6: return "bald"
    if f["skin_top"] > .3 and f["hair_top"] < 6500: return "crop"
    if f["side_low"] > 12500: return "long_curly" if (f["w110"] > 185 or f["top"] <= 35) else "long"
    if f["top"] <= 40 and f["rough"] > .5: return "spiky"
    if f["top"] <= 42 or f["w110"] > 185: return "curly"
    if f["side_low"] > 9800 or f["w110"] > 165: return "mullet"
    if f["hair_top"] < 6800: return "crop"
    return "short"


def build():
    out, cat, feats = {}, {}, {}
    for fn in sorted(os.listdir(PORTRAITS)):
        if not fn.endswith(".png"): continue
        pid = fn[:-4]; f = features(os.path.join(PORTRAITS, fn)); feats[pid] = f
        if pid in DISTINCT: hd = DISTINCT[pid]
        elif pid in FIX: hd = FIX[pid]
        else: hd = classify(f)
        out[pid] = hd
    counts = {}
    for v in out.values(): counts[v] = counts.get(v, 0) + 1
    # owner (heads board): "distinctive heads only on their one player". No FIX may name a distinctive head, and each one
    # is worn by exactly the man DISTINCT gives it to
    bad = [p for p, h in FIX.items() if not HEADS[h]["basic"]]
    assert not bad, "FIX hands a distinctive head to %s" % bad
    for p, h in out.items():
        assert HEADS[h]["basic"] or DISTINCT.get(p) == h, "%s wears the distinctive head %s" % (p, h)
    assert all(counts.get(h, 0) == 1 for h in set(DISTINCT.values())), [h for h in set(DISTINCT.values()) if counts.get(h, 0) != 1]
    assert len(set(DISTINCT.values())) == len(DISTINCT), "two men share a distinctive head"
    nb = sum(c for k, c in counts.items() if HEADS[k]["basic"]); nd = sum(c for k, c in counts.items() if not HEADS[k]["basic"])
    W98A = os.path.join(ROOT, "GameData", "Sprites", "W98A")
    # the game's table: a head with no picked drawing (not in the heads atlas) goes to its closest basic head
    game = {p: (h if h == "mullet" or h in PICKS else BACKUP.get(h, "short")) for p, h in out.items()}
    # "basic": the shared heads; the game's fallback for a man whose picture is not in the table (an edited squad) only
    # ever picks a squad mate wearing one of these, so a distinctive head never goes to a second man
    basic = sorted(h for h, v in HEADS.items() if v["basic"] and (h == "mullet" or h in PICKS))
    json.dump({"players": game, "basic": basic}, open(os.path.join(W98A, "heads_players.json"), "w"), separators=(",", ":"), sort_keys=True)
    json.dump({"counts": counts, "basic_players": nb, "distinct_players": nd, "features": feats, "players": out, "why": WHY},
              open(os.path.join(ROOT, "ArtWork", "heads", "catalogue.json"), "w"), indent=1, sort_keys=True)
    print("players %d: basic heads %d (%d types), distinctive %d (%d heads)" % (len(out), nb, sum(1 for k in counts if HEADS[k]["basic"]), nd, sum(1 for k in counts if not HEADS[k]["basic"])))
    print(sorted(counts.items(), key=lambda kv: -kv[1]))
    return out


if __name__ == "__main__":
    if sys.argv[1] == "build": build()
