"""Accounts for every file of the owner's 1998 UI pack: Tools/wc98/ui/catalog.json.

  python Tools/wc98/ui/catalog.py

For each sheet: what is on it, the crops taken (from cuts.json, written by build_ui98.py; portraits from portraits_report.json),
where they are drawn in the game, and why the rest is left out. Fails if a file of the pack has no entry."""
import os, json, hashlib
SRC = "ArtSource/WC98/ui_incoming"; HERE = os.path.dirname(os.path.abspath(__file__))
cuts = json.load(open(f"{HERE}/cuts.json")); rep = json.load(open(f"{HERE}/portraits_report.json", encoding="utf8")); marks = json.load(open(f"{HERE}/marks.json")); ven = json.load(open("GameData/UI/c98/venues.json", encoding="utf8"))
import sys; sys.path.insert(0, HERE); import portraits_find as F
NAT = {str(v): k for k, v in F.SHEETS.items()}

# sheet -> (what it is, where it is used, what is not used and why)
UI = {
    "1939": ("gold pixel alphabet, digits, symbols, gauges, sliders, check boxes", "the whole alphabet and digits, rebuilt on a 17-pixel grid with accents: every title, score and call-out (font_px98)", "gauges and sliders: one meter style is used everywhere (2043's empty track); its captions are baked text; the digit row repeats 2 and 3"),
    "1940": ("icons: condition faces, cards, sub arrows, medical cross, boot, cup, weather, clock, whistle, sound, gear, pad, keys, arrows", "pad glyphs A B X Y L1 R1 and d-pad in the hint bar; gear and clock on the options tile; whistle, cards and clock on match call-outs; wind for snow; sun, rain, faces, arrows and keys cut and ready", "boot and SNES-like pad: too close to real products; floodlight picture: 2048's weather tile is used; keyboard keys are drawn live so any key can be named"),
    "1941": ("32 waving flags", "checked against the game's own 1998 flags", "not drawn: they are clipped emoji-style shapes at 220 px; the game's flags are sharper, flat (they wave in code) and 1998-correct"),
    "1942": ("9-slice frames, ribbons, bars, tabs, button states, scoreboard shells", "model for the gold / blue / silver bevels and the tricolour rule under every header", "frames and buttons themselves: a second frame family beside 2073's would look stuck together; state names are baked text"),
    "1943": ("12 ground thumbnails in frames", "the same grounds are cut from 2046, 2048 and 2049, where they are larger", "second, smaller drawing of the same grounds"),
    "1944": ("four pitches from above", "striped pitch (top left), turned upright: team management", "chequered, muddy and tactics-board pitches: no such screen or surface in the game"),
    "1945": ("goals, balls, corner flags", "none", "match goals and flags are part of the 3D ground; two balls follow a real tournament ball's pattern; the game uses the five original balls"),
    "1949": ("HOME / AWAY frames, 12 kits, four sticker panel templates", "the plain shirt, shorts and socks, with the crest painted out, as tintable plates: kits of all 32 nations on every screen, shirt backs", "the other kits carry crests and maker's marks; stone, gold and cyan panels: another frame family; baked words"),
    "2042": ("panels, sliders, arrows, bracket, pointers, ball (fine pixel art)", "ball (menu pointer, strength balls, penalties), slider knob, arrow pointer; its bars and steppers are the model for the buttons", "window shells: 2073's frame is the one used; bracket: redrawn in code to fit 16 teams"),
    "2043": ("scoreboards, name plates, bars, radars, ribbons", "four ribbons with the words taken off and clean corners: every call-out, prices, tiers; empty track: every meter; plate: model for the name plates", "baked words (GOAL, HALF TIME, Player Name, SCORE); round radars: the game's radar shows the real pitch"),
    "2044": ("mock-up of a formation screen", "layout idea only", "real players' surnames, a rival game's screen layout and WORLD CUP 98 lettering"),
    "2045": ("nine sample stickers and a kit selection mock-up", "layout idea only", "portraits with real crests and look-alike faces; baked words"),
    "2046": ("grounds, goals, balls, flags, faces, buttons, boxes, bars, arrows, condensed pixel alphabet", "four ground pictures (Saint-Denis, Marseille, Paris, Lyon), captions left off", "wrong flags (Portugal twice), garbled caption, a ball with a real pattern; second alphabet: one pixel alphabet is used"),
    "2048": ("grounds, tactics pitch, weather tiles, trophies, flags, position badges, nameplates, stage banners", "four ground pictures (Nantes, Toulouse, Lens, Bordeaux); sun, night, rain and cloud tiles in match setup", "the real World Cup trophy; baked words; Yugoslavia's flag with a star is wrong for 1998"),
    "2049": ("grounds, sticker frames, kit selection, set-piece meters, flags, lights, icons, banners", "two ground pictures (Montpellier, Saint-Etienne); the white sticker frame is the model for the sticker's paper border; penalty lights are redrawn", "real console pad and memory card, three-stripe boot, crests on kits, baked words"),
    "2050": ("mode boards, formations, strategy, replay deck, stats, cursors, digits, map of France", "exhibition picture on the PLAY NOW tile, its bare gold behind the sticker and options tiles; deck buttons cut and ready", "the World Cup board shows the real trophy; baked words; blurred COUNTER badge"),
    "2051": ("mode boards, strategy, audio, stats", "two cups and a bracket on the COUPE tile", "real trophy and console card on other boards; baked words"),
    "2052": ("position, set-piece, camera and fitness boards", "none", "no such screens (kickers, captain, fitness) in the game; baked words"),
    "2053": ("teams, jerseys, trophy, credits boards", "none", "repeat of 2055 with the real trophy; baked words"),
    "2054": ("VS, practice, LAN, records boards", "none", "modes the game doesn't have; pads of a real console; baked words"),
    "2055": ("teams, jerseys, trophy, credits boards", "shirts and globe on the MY NATION tile, shirts and sliders on the EDITOR tile", "real trophy on the trophy board; baked words"),
    "2056": ("a collage of small boards", "none", "small repeats of the other sheets; baked words"),
    "2057": ("squad boards, replay deck, cursors", "none", "repeats; half-erased STATS panel; baked words"),
    "2058": ("team options, role badges, presets, words", "none", "repeats; badges are drawn live; baked words"),
    "2059": ("strategy boards, events, highlights", "none", "repeats; a highlight with real-looking lettering; baked words"),
    "2060": ("training, weather, cameras, words", "none", "modes the game doesn't have; BETTY is gibberish; baked words"),
    "2061": ("career boards, events, words", "none", "repeats; IN-GULE, Whistte and BETTY are gibberish"),
    "2062": ("tour, squad, hall of fame, stats boards", "none", "repeats of 2061 with the same gibberish"),
    "2063": ("nation name plates, VS badges, scoreboard, digits", "none", "plates with wrong and half-erased nations (CHOAI, two Englands); VS is drawn live"),
    "2064": ("TV scoreboard, GOAL / PENALTY boards, referee calls, player HUD, radar", "the idea of a fixed colour and icon for each call", "baked words; cartoon boards in a third style; three-stripe boot"),
    "2065": ("host city pictures, French banners, badges, player HUD", "none", "real player names, FRANCE '98 / MONDIAL '98 / COUPE DU MONDE banners, real ground names"),
    "2066": ("supporters with flares", "none", "McDonald's and FIFA boards and garbled lettering all along the stand"),
    "2071": ("balls", "none", "the real 1998 tournament ball with its emblem, and copies of its pattern; the five original balls are used instead"),
    "2072": ("manager boards over a TV gallery", "none", "two sheets blended into each other, half of it erased"),
    "2073": ("windows, ribbons, sticker frames, slots, badges", "window 1 and window 4 are the model for every panel (silver and gold keyline, gold corners, blue left and red right edge), the hexagon tab for panel titles", "ribbons: 2043's are used; sticker frames with a French flag baked in"),
    "2074": ("hero banners, portrait slots, HUD shells, small parts, words", "tricolour banner behind the title; gold arc with flags at the trophy; trapezoid shell: the score board in the match", "laurel with CHAMPIONSHIP HEADER baked in; MONDIAL 98; placeholder letters A B C"),
}
ROOM = {"2038": "dressing room: MY NATION, team management, name & kit", "2039": "press room: cup groups, messages", "2040": "tunnel: before a match", "2041": "TV gallery: options, knockout rounds, full time", "2067": "French supporters: winning the cup",
        "2068": "Paris street: main menu, packs, album cover page", "2069": "TV gallery celebrating: full time when you win"}
USE = {}
for v in ven["venues"]:
    for k in ("day", "evening", "night", "cloud"):
        for s in v[k]: USE.setdefault(s, []).append(f"{v['town']} ({k})")
for k in ("rain", "snow", "fog"):
    for s in ven[k]: USE.setdefault(s, []).append(f"any ground in {k}")
for s, t in (("2005", "title screen"), ("2003", "nation select"), ("2026", "opponent select"), ("2008", "penalties, cup menu"), ("1988", "another nation wins the cup")): USE.setdefault(s, []).append(t)

out, seen = {}, {}
for f in sorted(os.listdir(SRC)):
    b = open(f"{SRC}/{f}", "rb").read(); h = hashlib.sha1(b).hexdigest(); n = f.replace("IMG_", "").split(".")[0].split(" ")[0]; e = {"sha1": h, "bytes": len(b)}
    if h in seen: e.update(content="exact duplicate", used=False, why_not=f"same file as {seen[h]}"); out[f] = e; continue
    seen[h] = f
    if n == "1948": e.update(content="phone screenshot of a chat", used=False, why_not="not an asset; its small preview is sheet 1949")
    elif n == "1971": e.update(content="Croatia squad, 512 px preview", used=False, why_not="1974 is the full-size sheet")
    elif n == "1964": e.update(content="Yugoslavia squad, second version", used=False, why_not="1963 is the same squad; one is used")
    elif n in NAT:
        k = NAT[n]; R = rep[k]; used = sorted({int(v["source"].rsplit(" ", 1)[1]) for v in R.values() if v["source"].startswith("IMG_")}); lent = sorted({int(v["source"].rsplit(" ", 1)[1]) for q in rep.values() for v in q.values() if v["source"].startswith(f"redrawn from {k} ")})
        e.update(content=f"{k} squad portraits", nation=k, used=True, where="stickers, album, packs, editor, match plates and line-ups", portraits_used=used, heads_lent_to_other_squads=lent)
        if k == "japan": e["note"] = "only exists as a 512 px preview: rebuilt pixel by pixel, coarser than the rest"
        red = [p for p, v in R.items() if v["source"].startswith("redrawn")]
        if red: e["short_sheet"] = f"squad places {', '.join(red)} have heads redrawn from other sheets"
        if k == "nigeria": e["note"] = "23 portraits; no. 16 (a repeat of the first keeper in a field shirt) is left out"
        if k in ("france", "yugoslavia", "norway", "morocco"): e["replaced"] = "two white shoulder bars became one plain band"
        if k == "denmark": e["replaced"] = "maker's chevrons on the sleeves became plain white sleeves"
    elif n in UI:
        c, w, nw = UI[n]; e.update(content=c, used=bool(cuts.get(n)) or w != "none" and "idea" not in w, where=w, not_used=nw, crops=cuts.get(n, []))
    elif n in ROOM or n in USE or n in marks:
        e.update(content="painted scene" if n not in ROOM else "painted room / street scene", used=n in ROOM or n in USE, where=ROOM.get(n, "; ".join(USE.get(n, []))) or "none", file=f"GameData/UI/c98/bg/{n}.jpg", painted_out=[m["what"] for m in marks.get(n, [])])
        if not e["used"]: e["why_not"] = "near copy of a scene already used for the same ground and light"
    else: raise SystemExit(f"no entry for {f}")
    out[f] = e
out = {"pack": SRC, "files": len(out), "missing": {"italy": "no sheet in the pack: 22 men made from other squads' heads in a blue shirt"}, "sheets": out}
json.dump(out, open(f"{HERE}/catalog.json", "w", encoding="utf8"), indent=1, ensure_ascii=False)
S = out["sheets"]; print(len(S), "files;", sum(v["used"] for v in S.values()), "used;", "unused scenes:", [k for k, v in S.items() if not v["used"] and "scene" in v["content"]])
