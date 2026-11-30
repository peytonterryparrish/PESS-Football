"""Builds the 92-club English pyramid (v0.11) from the owner's NOV28 badge pack (repeatable, deterministic):
  GameData/Clubs/clubs.json        92 clubs in 4 leagues (20/24/24/24): fictional name (the pack's in-game alias), short code,
                                   city, stadium name, prestige tier 1..5, league 1..4, home/away/keeper kits, badge, art slug
  GameData/Badges/C0NN.png         256x256 badge (transparent PNG, from the pack's Paper2D PNGs)
  GameData/Badges/C0NN_80.png      80x80 downscale
  GameData/Leagues/leagues.json    the 4 league names + emblems (GameData/Leagues/L1..L4.png, _80)
  GameData/Squads/C0NN.json        a starting squad per club (24 fictional players, stats fitting the tier)
The pack's real club names are only read here to line the rows up with the existing stadium/fan art; they are never written.
Run:  python -I Tools/pipeline/build_clubs_92.py
"""
import csv, json, os, random, re, shutil
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
PACK = os.path.join(ROOT, "ArtSource", "Packs", "NOV28", "NEW ART ASSESTS NOV 28")
BADGES = os.path.join(PACK, "superstar96_english_4leagues_92clubs_badges_svg_png")
CSV = os.path.join(PACK, "superstar96_english_92clubs_badge_mapping.csv")
GD = os.path.join(ROOT, "GameData")

def mk(d): os.makedirs(d, exist_ok=True); return d

# ---------------------------------------------------------------- fictional towns and grounds (one per club, CSV order)
CITIES = ['Hollowbridge', 'Ambleforth', 'Cheswick Bay', 'Bramblewick', 'Gullhaven', 'Kestonbury', 'Crowmarsh Vale', 'Merrowport', 'Thornmere', 'Aireholme', 'Merrowport', 'Irwellby', 'Irwellby', 'Tynewold', 'Trentholme', 'Wearbridge', 'Hollowbridge', 'Bowmarsh', 'Forgeley', 'Pendlewick', 'Brumwell Heath', 'Ribblesdown', 'Avonmere', 'Charnwick', 'Sowerton Green', 'Derwentby', 'Humberwick', 'Orwellstead', 'Soarford', 'Teesholme', 'Docklow', 'Yarebridge', 'Isisford', 'Gosmere Harbour', 'Ribbleford', 'Ravenmoor', 'Sheafborough', 'Sheafborough', 'Itchenport', 'Potterton', 'Tawe Bay', 'Colneford', 'Hawthorn Edge', 'Deesworth', 'Dearnholt', 'Fyldesea', 'Croalbury', 'Calderwick', 'Trentside Moor', 'Taff Haven', 'Belmoor Down', 'Exmoor Quay', 'Holmewick', 'Leystow', 'Witham Cross', 'Leaford', 'Maunbridge', 'Nenford', 'Nenmouth', 'Tamar Sound', 'Burslow', 'Kennetbury', 'Donholme', 'Fairlow Green', 'Merseyfold', 'Dougleton', 'Plough Common', 'Wyebury', 'Hyndburn Vale', 'Furness Point', 'Frome Hollow', 'Ravensholt', 'Camford', 'Chelt Spa', 'Spireton', 'Layer Cross', 'Wealdbury', 'Weaverby', 'Wyrebank', 'Medway Priory', 'Freshney Haven', 'Nidd Spa', 'Ousel Cross', 'Usk Harbour', 'Trentwick', 'Boundary Moor', 'Irwell Cross', 'Severn Meadow', 'Wilts Down', 'Wirral Point', 'Tamebury', 'Stroudwick']
GROUNDS = ['Kestrel Park', 'Larkspur Ground', 'Copperbeech Fields', 'Ironmonger Road', 'Wrenfield Stadium', 'Sallowmead Rise', 'Thistlebank Lane', 'Cobblestone Meadow', 'Harrowmere Park', 'Blackthorn Ground', 'Merrow Dock Fields', 'Saltings Road', 'Wickerby Stadium', 'Foxglove Rise', 'Hartwell Lane', 'Amberwick Meadow', 'Brackenbury Park', 'Coldwater Ground', 'Dovecote Fields', 'Elderwood Road', 'Fennimore Stadium', 'Gorsedale Rise', 'Hazelbrook Lane', 'Juniper Meadow', 'Kingfisher Park', 'Lantern Ground', 'Marigold Fields', 'Nettlecombe Road', 'Oakapple Stadium', 'Pennywhistle Rise', 'Quillbrook Lane', 'Rookery Meadow', 'Sandpiper Park', "Tanner's Ground", 'Umberleigh Mill Fields', 'Vinegar Hill Road', 'Willowmere Stadium', 'Yewtree Rise', 'Alderbank Lane', 'Bellfounder Meadow', 'Candlemaker Park', 'Drovers Ground', 'Eelpie Fields', 'Flaxmill Road', 'Gannet Stadium', 'Heronsgate Rise', 'Inkwell Lane', 'Jackdaw Meadow', 'Kilnworth Park', 'Lockkeeper Ground', 'Maltings Fields', 'Netherwood Road', 'Orchard Gate Stadium', 'Pinfold Rise', 'Quarry Bank Lane', 'Ropewalk Meadow', 'Skylark Park', 'Tollbar Ground', 'Upper Weir Fields', 'Viaduct Road', 'Watermill Stadium', 'Yarnspinner Rise', 'Brickfield Lane', 'Chandler Meadow', 'Dyehouse Park', 'Ferryman Ground', 'Glassworks Fields', 'Hopkiln Road', 'Ironbridge Wharf Stadium', 'Jubilee Mill Rise', 'Kettleworth Lane', 'Limekiln Meadow', 'Millrace Park', 'Nailmaker Ground', 'Osier Fields', 'Pumphouse Road', 'Rivermead Stadium', 'Saddler Rise', 'Tithebarn Lane', 'Weavers Meadow', 'Bargeman Park', "Cooper's Ground", 'Dairyfold Fields', 'Fieldfare Road', 'Goldcrest Stadium', 'Hayloft Rise', 'Lapwing Lane', 'Mistlethrush Meadow', 'Nightjar Park', 'Ploughwright Ground', 'Starling Fields', 'Thrushcross Road']
assert len(CITIES) == 92 and len(GROUNDS) == 92 and len(set(GROUNDS)) == 92

# prestige 1..5 (how the game rates a club today: 5 elite .. 1 small), by the pack's badge code
PRESTIGE = {
    "ARS": 5, "LIV": 5, "MCI": 5, "CHE": 5, "MUN": 4, "TOT": 4, "NEW": 4, "AVL": 4, "EVE": 4, "WHU": 4, "NFO": 4, "BHA": 4,
    "BOU": 3, "BRE": 3, "CRY": 3, "FUL": 3, "LEE": 4, "SUN": 3, "WOL": 3, "BUR": 3,
    "LEI": 4, "SOU": 4, "IPS": 3, "MID": 3, "SHU": 3, "SHW": 3, "STK": 3, "WBA": 3, "NOR": 3, "DER": 3, "BIR": 3, "BLB": 3,
    "BRC": 3, "COV": 3, "HUL": 3, "MIL": 3, "POR": 3, "PNE": 3, "QPR": 3, "SWA": 3, "WAT": 3, "CHA": 2, "OXF": 2, "WRX": 2,
    "BOL": 3, "CAR": 3, "HUD": 3, "LUT": 3, "BAR": 2, "BPL": 2, "BRA": 2, "PLY": 2, "REA": 2, "ROT": 2, "WIG": 2, "PVL": 2,
    "STO_C": 2, "PET": 2, "LIN": 2, "MAN": 2, "LEY": 2, "EXE": 2, "DON": 2, "NOR_T": 2, "WYC": 2, "WIM": 2, "BRT": 1, "STE": 1,
    "BRR": 2, "GRI": 2, "NOT": 2, "OLD": 2, "SWI": 2, "MKD": 2, "TRA": 2, "CHF": 2, "CAM": 1, "CHT": 1, "COL": 1, "CRA": 1,
    "CRE": 1, "FLE": 1, "GIL": 1, "HAR": 1, "NEW_C": 1, "SAL": 1, "SHR": 1, "WAL": 1, "ACC": 1, "BAR_A": 1, "BRO": 1, "BRF": 1,
}
LABEL = {5: "Elite", 4: "Major", 3: "Established", 2: "Established", 1: "Small"}
FORMATION = {5: "4-3-3", 4: "4-3-3", 3: "4-4-2", 2: "4-4-2", 1: "4-4-2"}

# ---------------------------------------------------------------- colours / clash test (PFWorld::KitsClash in Python)
def rgb(h): h = h.lstrip("#"); return tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))
def dist(a, b): a, b = rgb(a), rgb(b); return sum(abs(x - y) for x, y in zip(a, b))
def lum(a): r, g, b = rgb(a); return 0.299 * r + 0.587 * g + 0.114 * b
def clash(a, b):
    if dist(a, b) < 0.45: return True
    return lum(a) < 0.36 and lum(b) < 0.36 and abs(lum(a) - lum(b)) < 0.22
WHITE, NAVY, BLACK, YELLOW = "#F2F5F8", "#142454", "#1A1E28", "#F2C024"
KEEPERS = ["#2E8B3A", "#F2C024", "#1A1E28", "#E8641A", "#6A3FA0", "#7A8696", "#18A8A0", "#D23C8C"]

def kit(shirt, trim, shorts, socks, pattern="solid"):
    return {"shirt": shirt, "trim": trim, "shorts": shorts, "socks": socks, "pattern": pattern}

def kits_for(p, s, t, badge_pattern):
    pat = {"vertical_stripes": "vertical", "hoops": "hoops", "halved": "halves"}.get(badge_pattern, "solid")
    stripe = s if pat != "solid" else (t if dist(t, p) > 0.6 else s)
    if pat != "solid" and dist(s, p) < 0.5: pat = "solid"           # stripes of near-same colours read as one
    shorts = s if (lum(s) > 0.85 or lum(s) < 0.25) and dist(s, p) > 0.5 else (BLACK if lum(p) > 0.85 else p)
    home = kit(p, stripe, shorts, p if pat == "solid" else shorts, pat)
    # away: the secondary colour if it reads apart from the home shirt (and its stripes), else white / navy / yellow
    cand = [s, WHITE, NAVY, YELLOW, BLACK, "#D41E2A", "#1E9648", "#6BC4EA"]
    ok = [c for c in cand if not clash(c, p) and not (pat != "solid" and clash(c, stripe)) and dist(c, p) > 0.9]
    away_c = ok[0] if ok else max(cand, key=lambda c: min(dist(c, p), dist(c, stripe)))
    away_trim = p if dist(p, away_c) > 0.6 else (BLACK if lum(away_c) > 0.5 else WHITE)
    away_shorts = away_c if lum(away_c) > 0.85 or lum(away_c) < 0.25 else (WHITE if lum(away_c) < 0.5 else BLACK)
    away = kit(away_c, away_trim, away_shorts, away_c)
    # keepers: away from both outfield shirts, and the second away from the first
    k1 = next(c for c in KEEPERS if not clash(c, p) and not clash(c, away_c) and not clash(c, stripe))
    k2 = next(c for c in KEEPERS if c != k1 and not clash(c, p) and not clash(c, k1) and not clash(c, away_c))
    kd = lambda c: kit(c, WHITE if lum(c) < 0.5 else BLACK, BLACK if lum(c) > 0.3 else c, c)
    return {"home": home, "away": away, "keeper1": kd(k1), "keeper2": kd(k2)}

def short_code(alias, used):
    w = [x for x in re.split(r"[^A-Za-z]+", alias) if x]
    cands = []
    if len(w) >= 3: cands.append(w[0][0] + w[1][0] + w[2][0])
    if len(w) >= 2: cands += [w[0][0] + w[1][:2], w[0][:2] + w[1][0], w[0][0] + w[-1][:2], w[0][:2] + w[-1][0]]
    cands += [w[0][:3], w[0][0] + w[-1][0] + w[-1][-1]]
    for c in cands:
        c = c.upper()
        if c not in used: used.add(c); return c
    for k in range(10):
        c = (w[0][:2] + str(k)).upper()
        if c not in used: used.add(c); return c

# ---------------------------------------------------------------- players (PFWorld::RandomName pools, fictional)
FIRST = "Alan Barry Craig Darren Danny Gary Gareth Jamie Jermaine Kieran Lee Marcus Neil Paul Rob Ryan Scott Shaun Steve Tom Wayne Ade Kofi Luis Marek Nico Olly Rio Sol Tony Zak Callum Dean Ellis Femi Harvey Ian Jonjo Kev Lenny Mo Nathan Phil Reece Stuart Theo Vince Wes Alfie Billy Charlie Dom Eddie Frankie George Harry Jack Josh Kai Leon Max Ollie Sam Toby".split()
LAST = ("Ashworth Bramley Calloway Danbury Ellison Fenwick Gristwood Hartigan Ingleby Jessop Kettering Lomax Marlow Netherton Okafor Pemberton Quarmby "
        "Rowntree Sowerby Thwaite Underhill Varley Whitlock Yardley Ashcroft Crowther Dunmore Eastwood Fairclough Garside Holroyd Illingworth Kenyon Lister "
        "Mensah Norcross Oduya Pickering Radcliffe Shacklock Tranter Walmsley Adeyemi Brennan Duffy Haddock Kowalski Lindqvist Mbeki Novak O'Rourke Sandoval "
        "Tiernan Wainwright Akinola Byrne Ackroyd Allerton Appleyard Birtwistle Blenkinsop Bottomley Brearley Cawthorne Clegg Cottam Dewhurst Drabble Entwistle "
        "Fothergill Gaukroger Greenhalgh Haworth Hepworth Horsfall Ibbotson Kershaw Lightfoot Lumb Midgley Mottram Murgatroyd Nuttall Oldroyd Ormerod Pilling "
        "Pollard Quayle Ramsbottom Rishworth Scargill Sutcliffe Tattersall Thistlethwaite Turton Uttley Wadsworth Whiteley Wolstenholme Ackerley Bancroft "
        "Crabtree Fawcett Gledhill Halliwell Holgate Inskip Jowett Kitching Mellor Naylor Ogden Priestley Raistrick Sedgwick Shuttleworth Thackray Adewale "
        "Balogun Mwangi Osei Quigley Rourke Tolan Varga Zelenko").split()
ABROAD = {  # region name (as the game spells it) -> (first names, surnames)
    "Western Europe": ("Luca Jonas Pieter Emil Bram Hugo".split(), "Van Damme;Lefevre;Brandt;De Groot;Moreau;Keller;Janssens;Vogt".split(";")),
    "Southern Europe": ("Mateo Rafael Tomas Dario Nuno Paolo".split(), "Romero Bianchi Ferreira Navarro Esposito Duarte Carvalho Lombardi".split()),
    "Eastern Europe": ("Andrei Nikola Marek Pavel Bogdan Igor".split(), "Kowal Popescu Horvat Dvorak Ivanov Szabo Petrak Wolny".split()),
    "Scandinavia": ("Sven Emil Lars Anders Mikkel Oskar".split(), "Lindgren Haugen Nielsen Virtanen Berg Dahl Solberg Aasen".split()),
    "West Africa": ("Kwame Moussa Ibrahim Kofi Seydou Chidi".split(), "Mensah Diallo Okonkwo Traore Asante Adebayo Ouattara Boateng".split()),
    "North Africa": ("Youssef Karim Amine Nabil Rachid Sami".split(), "Benali;Haddad;Mansour;El Amrani;Saidi;Brahimi;Zerrouki;Belhadj".split(";")),
    "South America": ("Thiago Mateo Diego Bruno Facundo Joao".split(), "Oliveira Gomez Alvarez Santos Rojas Cabrera Pereyra Acosta".split()),
    "Scotland & Ireland": (FIRST, "McAllister Doherty Fraser Quinn Kearney Mulgrew Lennox Brannigan".split()),
}
ROLES = ["GK"] * 3 + ["DEF"] * 8 + ["MID"] * 8 + ["FWD"] * 5
BASE = [71, 61, 54, 48]        # PFCareerData GDivBaseOvr, by league
STATS = ["pace", "accel", "agility", "control", "passing", "shooting", "heading", "tackling", "positioning", "reactions", "stamina", "keeping"]

def roll(r, ovr, role):
    def S(b): return max(1, min(99, round(ovr + b + r.gauss(0, 1) * 8)))
    gk, de, fw = role == "GK", role == "DEF", role == "FWD"
    st = {"pace": S(5 if fw else -15 if gk else 0), "accel": S(5 if fw else -10 if gk else 0), "agility": S(0), "control": S(-6 if de else 3),
          "passing": S(6 if role == "MID" else 0), "shooting": S(9 if fw else -12 if de else -30 if gk else 0), "heading": S(6 if de else 0),
          "tackling": S(10 if de else -14 if fw else -25 if gk else 0), "positioning": S(0), "reactions": S(0), "stamina": S(0),
          "keeping": S(8) if gk else r.randint(1, 15)}
    return st

def squad(r, league, prestige):
    base = BASE[league - 1] + (prestige - 3) * 3
    used, out = set(), []
    numbers = {"GK": [1, 13, 25], "DEF": [2, 3, 4, 5, 6, 12, 15, 16], "MID": [7, 8, 10, 11, 14, 17, 18, 20], "FWD": [9, 19, 21, 22, 23]}
    for k, role in enumerate(ROLES):
        first_choice = k < 1 or 3 <= k < 7 or 11 <= k < 15 or 19 <= k < 21
        age = max(17, min(36, int(17 + abs(r.gauss(0, 1)) * 6 + r.randint(0, 7))))
        home_share = 0.5 if league <= 2 else 0.8
        if r.random() < home_share: region = "England" if r.random() < 0.85 else "Scotland & Ireland"
        else: region = r.choice(list(ABROAD))
        for _ in range(60):
            if region == "England": f, l = r.choice(FIRST), r.choice(LAST)
            else: f, l = r.choice(ABROAD[region][0]), r.choice(ABROAD[region][1])
            if l not in used: break
        used.add(l)
        ovr = base + int(r.gauss(0, 1) * 5) + (3 if first_choice else -3)
        st = roll(r, ovr, role)
        mean = round(sum(v for kk, v in st.items() if kk != "keeping") / 11)
        head = 0
        if age <= 18: head = 6 + r.randint(0, 17)
        elif age <= 21: head = 3 + r.randint(0, 13)
        elif age <= 24: head = r.randint(0, 7)
        out.append({"name": f"{f[0]}. {l}", "position": role, "age": age, "number": numbers[role].pop(0), "nationality": region,
                    "potential": min(97, ovr + head), "stats": st})
    return out

def main():
    rows = list(csv.DictReader(open(CSV, encoding="utf-8")))
    old = json.load(open(os.path.join(GD, "Clubs", "clubs.json"), encoding="utf-8"))
    art_slugs = [c["slug"] for c in old]
    slug_of = lambda name: re.sub(r"[^a-z0-9]+", "-", name.lower().replace("&", "")).strip("-")
    clubs = [r for r in rows if r["type"] == "Club"]
    leagues = [r for r in rows if r["type"] == "League"]
    assert len(clubs) == 92 and len(leagues) == 4
    matched = {slug_of(r["real_team_name"]) for r in clubs} & set(art_slugs)
    spare = [s for s in art_slugs if s not in matched]          # art of clubs no longer in the 92, lent to the newcomers
    spare.sort(key=lambda s: (s != "wimbledon-fc", s))
    bd, sd, ld = mk(os.path.join(GD, "Badges")), mk(os.path.join(GD, "Squads")), mk(os.path.join(GD, "Leagues"))
    league_of = {"Premier League": 1, "EFL Championship": 2, "EFL League One": 3, "EFL League Two": 4}
    used_codes, out = set(), []
    for i, r in enumerate(clubs):
        cid = f"C{i + 1:03d}"
        lg = league_of[r["league_tier"]]
        s = slug_of(r["real_team_name"])
        art = s if s in matched else spare.pop(0)
        pr = PRESTIGE[r["code"]]
        src = os.path.join(BADGES, r["png_path"])
        im = Image.open(src).convert("RGBA")
        if im.size != (256, 256): im = im.resize((256, 256), Image.LANCZOS)
        im.save(os.path.join(bd, cid + ".png"))
        im.resize((80, 80), Image.LANCZOS).save(os.path.join(bd, cid + "_80.png"))
        out.append({
            "id": cid, "name": r["in_game_alias"], "short": short_code(r["in_game_alias"], used_codes),
            "city": CITIES[i], "stadium_name": GROUNDS[i], "league": lg, "tier": pr, "tier_label": LABEL[pr],
            "kits": kits_for(r["primary_color"], r["secondary_color"], r["trim_color"], r["pattern"]),
            "badge": f"GameData/Badges/{cid}.png", "badge_small": f"GameData/Badges/{cid}_80.png",
            "slug": art, "stadium": art,
        })
        rr = random.Random(1000 + i)
        json.dump({"club": cid, "formation": FORMATION[pr], "players": squad(rr, lg, pr)},
                  open(os.path.join(sd, cid + ".json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    # the old 93rd club's badge goes
    for f in ("C093.png", "C093_80.png"):
        if os.path.exists(os.path.join(bd, f)): os.remove(os.path.join(bd, f))
    json.dump(out, open(os.path.join(GD, "Clubs", "clubs.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    names = ["Premier Division", "The Championship", "League One", "League Two"]
    shorts = ["PREM", "CHAMP", "L1", "L2"]
    lj = []
    for k, r in enumerate(leagues):
        im = Image.open(os.path.join(BADGES, r["png_path"])).convert("RGBA")
        im.save(os.path.join(ld, f"L{k + 1}.png")); im.resize((80, 80), Image.LANCZOS).save(os.path.join(ld, f"L{k + 1}_80.png"))
        lj.append({"id": f"L{k + 1}", "name": names[k], "short": shorts[k], "emblem": f"GameData/Leagues/L{k + 1}.png",
                   "emblem_small": f"GameData/Leagues/L{k + 1}_80.png"})
    json.dump(lj, open(os.path.join(ld, "leagues.json"), "w", encoding="utf-8"), indent=1)
    print("clubs", len(out), {l: sum(1 for c in out if c["league"] == l) for l in (1, 2, 3, 4)}, "lent art:", [c["slug"] for c in out if c["slug"] not in matched])

if __name__ == "__main__":
    main()
