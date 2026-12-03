"""Builds the 32 nations of the 1998 summer: data, squads, match figures and menu figures.

  python -I Tools/coupe/build_nations.py [data] [sprites]        (no argument = both)

In:  ArtSource/WC98/nations/<nation>/player.png, keeper.png   (the owner's sprites, never changed)
Out: GameData/Nations/nations.json            names, groups, strength, kit colours
     GameData/Nations/squads/<nation>.json    22 invented players each (edit freely; Mods/Nations/<nation>.json overrides)
     GameData/Nations/figures/<nation>_{player,keeper,away}.png     menu figures (560 px tall)
     GameData/Nations/busts/<nation>_{player,keeper}.png            sticker placeholders until the owner's portraits arrive
     GameData/Sprites/W98/<nation>_{player,keeper,away}.{png,json}  match figures: ONE still pose, no animation

Nothing moves here on purpose: the owner approves every animation before it may enter the match. A take is added by
putting its baked frames beside the still (see "anims" in Tools/pipeline/build_c1_atlas.py); none is approved yet.

"away" is a machine recolour of the owner's home kit (shirt colour and change colour swapped on the kit pixels only) so
two sides in the same colour can play each other until real change kits are drawn."""
import json, os, random, sys, zlib
import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "ArtSource", "WC98", "nations")
NAT = os.path.join(ROOT, "GameData", "Nations")
SPR = os.path.join(ROOT, "GameData", "Sprites", "W98")

# id: name, code, group, strength 1..5, rating, confederation, colours (shirt trim shorts socks), change shirt, keeper shirt, formation
N = {
    "brazil": ("Brazil", "BRA", "A", 5, 84, ("#F8DC1C", "#0A8A3C", "#1C4FC4", "#F4F4F4"), "#2450C8", "#14603A", "4-4-2"),
    "scotland": ("Scotland", "SCO", "A", 2, 70, ("#1B2550", "#F4F4F4", "#F4F4F4", "#1B2550"), "#F2C61E", "#D8252C", "5-3-2"),
    "morocco": ("Morocco", "MAR", "A", 2, 71, ("#108A50", "#D02030", "#D02030", "#108A50"), "#F4F4F4", "#28C0E8", "4-4-2"),
    "norway": ("Norway", "NOR", "A", 3, 74, ("#D42430", "#F4F4F4", "#F4F4F4", "#D42430"), "#F4F4F4", "#A8A8AC", "4-3-3"),
    "italy": ("Italy", "ITA", "B", 5, 82, ("#1C50D0", "#F4F4F4", "#F4F4F4", "#1C50D0"), "#F4F4F4", "#A8A8AC", "4-4-2"),
    "chile": ("Chile", "CHI", "B", 3, 74, ("#D02430", "#1C4CB8", "#1C4CB8", "#F4F4F4"), "#F4F4F4", "#F0C818", "5-3-2"),
    "cameroon": ("Cameroon", "CMR", "B", 2, 71, ("#14633A", "#F0C818", "#D02430", "#F0C818"), "#F0C818", "#F08018", "4-4-2"),
    "austria": ("Austria", "AUT", "B", 2, 71, ("#F4F4F4", "#181818", "#181818", "#F4F4F4"), "#C42028", "#242424", "5-3-2"),
    "france": ("France", "FRA", "C", 5, 83, ("#2048C8", "#F4F4F4", "#F4F4F4", "#D42430"), "#F4F4F4", "#F0C818", "4-3-3"),
    "south-africa": ("South Africa", "RSA", "C", 1, 67, ("#F4F4F4", "#F0B818", "#181818", "#F4F4F4"), "#F0C018", "#6A28B0", "4-4-2"),
    "saudi-arabia": ("Saudi Arabia", "KSA", "C", 1, 65, ("#F4F4F4", "#108A50", "#F4F4F4", "#F4F4F4"), "#108A50", "#202420", "4-4-2"),
    "denmark": ("Denmark", "DEN", "C", 4, 78, ("#C82030", "#F4F4F4", "#F4F4F4", "#C82030"), "#F4F4F4", "#1C9088", "4-4-2"),
    "spain": ("Spain", "ESP", "D", 4, 80, ("#D02028", "#F0C018", "#1B2E78", "#1B2E78"), "#F4F4F4", "#1C3C98", "4-3-3"),
    "nigeria": ("Nigeria", "NGA", "D", 3, 76, ("#128A48", "#F4F4F4", "#F4F4F4", "#128A48"), "#F4F4F4", "#6A20B0", "4-4-2"),
    "paraguay": ("Paraguay", "PAR", "D", 3, 73, ("#D02430", "#F4F4F4", "#2048C0", "#F4F4F4"), "#78B8E8", "#202024", "5-3-2"),
    "bulgaria": ("Bulgaria", "BUL", "D", 2, 72, ("#F4F4F4", "#108A50", "#108A50", "#D02430"), "#D02430", "#F0D018", "4-3-3"),
    "netherlands": ("Netherlands", "NED", "E", 5, 83, ("#F07018", "#181818", "#F4F4F4", "#F07018"), "#F4F4F4", "#E8E018", "4-4-2"),
    "belgium": ("Belgium", "BEL", "E", 3, 74, ("#D02028", "#F0C818", "#D02028", "#D02028"), "#F4F4F4", "#104838", "4-4-2"),
    "south-korea": ("South Korea", "KOR", "E", 2, 69, ("#D83038", "#2048C8", "#2048C8", "#D83038"), "#F4F4F4", "#202024", "5-3-2"),
    "mexico": ("Mexico", "MEX", "E", 3, 74, ("#106848", "#F4F4F4", "#F4F4F4", "#D02430"), "#F4F4F4", "#E86090", "4-4-2"),
    "germany": ("Germany", "GER", "F", 5, 81, ("#F4F4F4", "#181818", "#181818", "#F4F4F4"), "#107848", "#105040", "5-3-2"),
    "usa": ("United States", "USA", "F", 1, 68, ("#F4F4F4", "#1B2E68", "#1B2E68", "#F4F4F4"), "#C82030", "#105838", "4-4-2"),
    "yugoslavia": ("Yugoslavia", "YUG", "F", 4, 79, ("#2048C8", "#F4F4F4", "#F4F4F4", "#F4F4F4"), "#F4F4F4", "#A8A8AC", "4-4-2"),
    "iran": ("Iran", "IRN", "F", 1, 68, ("#F4F4F4", "#D02430", "#F4F4F4", "#F4F4F4"), "#D02430", "#D82428", "5-3-2"),
    "romania": ("Romania", "ROU", "G", 4, 78, ("#F0D018", "#2048C0", "#F0D018", "#F0D018"), "#D02430", "#281830", "4-4-2"),
    "colombia": ("Colombia", "COL", "G", 3, 75, ("#F0D018", "#1B2E78", "#1B2E78", "#D02430"), "#1B2E78", "#18A8B0", "4-4-2"),
    "england": ("England", "ENG", "G", 4, 81, ("#F4F4F4", "#1B2E68", "#1B2E68", "#F4F4F4"), "#C82030", "#E8C020", "5-3-2"),
    "tunisia": ("Tunisia", "TUN", "G", 1, 67, ("#F4F4F4", "#D02430", "#F4F4F4", "#F4F4F4"), "#D02430", "#D02430", "4-4-2"),
    "argentina": ("Argentina", "ARG", "H", 5, 83, ("#78B8E8", "#F4F4F4", "#181818", "#F4F4F4"), "#1B2E68", "#108A50", "4-4-2"),
    "jamaica": ("Jamaica", "JAM", "H", 1, 66, ("#F0D018", "#108A40", "#181818", "#F0D018"), "#108A40", "#F0D018", "5-3-2"),
    "japan": ("Japan", "JPN", "H", 1, 69, ("#2038C8", "#F4F4F4", "#F4F4F4", "#2038C8"), "#F4F4F4", "#F07018", "5-3-2"),
    "croatia": ("Croatia", "CRO", "H", 4, 80, ("#F4F4F4", "#E02030", "#F4F4F4", "#2048C0"), "#2048C0", "#182858", "5-3-2")}

# invented players: 22 surnames a nation, in the sound of its language; no name of that summer's real squads
NAMES = {
    "brazil": ("ABCDEFGJLMNPRSTVW", "Andarilho Bezerra Candeia Drumond Espindola Figueira Guimar Itapua Jatoba Lacerda Mourao Nogueira Oitica Pitanga Quaresma Rezende Sabia Tavora Urubatan Vasques Xavante Zanoni"),
    "scotland": ("ABCDEFGIJKLMNRSW", "Abernethy Balgowan Carnegie Drummore Elphick Farquhar Galbraith Heriot Inverarity Jardine Kinloch Lochhead MacAskill MacCorran Nairn Ogilvie Pitcairn Rannoch Strachur Tulloch Urquhart Wemyss"),
    "morocco": ("ABDFHIJKMNORSTYZ", "Aberkane Bensaid Cherradi Doukkali Essaouri Fassili Guennouni Haddaoui Idrissi Jabrane Kettani Lahlou Mernissi Nejjari Ouazzani Qabbaj Rifai Sefrioui Tazi Wahbi Yacoubi Zemmouri"),
    "norway": ("ABEFGHIJKLMOPRST", "Aasgard Brattvik Dalheim Engelund Fossvik Grindem Haugland Isdahl Jorvik Kvernes Lundvoll Moldestad Nordbakk Oppdal Pryvik Ravnaas Skogheim Tveitvik Ulvestad Vikoren Westgard Ytrehus"),
    "italy": ("ABCDEFGILMNPRSTV", "Acquaviva Bellafonte Cardellini Dellamorte Ermellino Fontebasso Gualandri Invernizzi Lanciani Mezzanotte Nardicchia Orsolini Pontevecchio Quattrini Roccaforte Santarossa Tagliaferri Ughetti Valsecchi Zampieri Castelnovo Bracciolini"),
    "chile": ("ACDEFGHIJLMNPRSV", "Aravena Bustamante Cauquenes Donoso Echeverria Fuenzalida Gallardete Huenchumil Iriarte Jaraquemada Larrain Manquehue Nahuelpan Ossandon Pichilemu Quilodran Retamal Sotomayor Tronquoy Undurraga Valdivieso Yrarrazabal"),
    "cameroon": ("ABCDEFGJLMNPRSTY", "Abanda Bikoro Dibango Ebanda Fotso Gwangwa Heumou Kamdem Loumou Mbarga Nkolo Ondobo Penda Ruben Sangong Tchamba Wandji Yombi Zambo Mvogo Atemkeng Njifon"),
    "austria": ("ABCDEFGHJKLMNPRT", "Achleitner Bergmoser Dornauer Edlinger Felbermayr Gschwandtl Hinterholz Kaltenegger Lechthaler Moosbrugger Neuwirth Obermair Pichlbauer Rauchegger Schneeweis Thalhammer Unterberger Vorderegg Waldegger Zirbenauer Krennmayr Steinlechner"),
    "france": ("ABCDEFGHJLMNPRSTY", "Aubrac Beauchene Carpentier Delacourt Esterel Fontenoy Garance Hautefeuille Jolivet Lavandier Montclar Navarre Ormesson Perigault Quincampoix Rochebrune Sauvignac Tourneciel Vauclair Villebois Belmontet Chantereau"),
    "south-africa": ("ABDEGJKLMNPRSTVZ", "Bhengu Cebekhulu Dlamuka Fourie Gqoba Hlatshwayo Jacobsz Kubheka Lephoto Mabuza Ndimande Oosthuizen Phiri Radebane Sithole Tshivhase Uys Vilakazi Xulu Zwane Mokwena Steenkamp"),
    "saudi-arabia": ("AFHIJKMNOSTWYZ", "Al-Abdan Al-Bishi Al-Dakhil Al-Fahadi Al-Ghanim Al-Hazmi Al-Juhani Al-Kathir Al-Luhaidan Al-Mutlaq Al-Najdi Al-Omair Al-Qahtan Al-Rashdan Al-Saif Al-Turki Al-Utaibi Al-Wabil Al-Yami Al-Zamil Al-Harthi Al-Sudais"),
    "denmark": ("ABCEFGHJKLMNPRST", "Aabenraa Bakkegaard Dybvad Egeskov Fuglsang Gammelgaard Hvidberg Isager Jernholm Kjeldgaard Lindegaard Mosegaard Noerregaard Overgaard Ravnsborg Skovgaard Thorsager Uldall Vestergreen Winther Ostergreen Birkeholm"),
    "spain": ("ABCDEFGIJLMNPRSV", "Altamira Belmonte Casariego Dehesa Escalante Fuenmayor Grijalba Hontoria Ibarguren Jarabo Lizarralde Madariaga Navacerrada Olmedilla Penaranda Quintanar Robledillo Santillana Torrecilla Urdaneta Valderrey Zumarraga"),
    "nigeria": ("ABCDEFGIJKMNOPSTU", "Abiodun Babayemi Chukwuka Danjuma Ebiloma Falodun Gbadamosi Igwebuike Jegede Kalejaiye Lawanson Maduabuchi Nnadozie Obiakor Ogunsola Onwuemelie Sanusi Tijjani Udogwu Wokocha Yerima Zakariya"),
    "paraguay": ("ABCDEFGHJLMNPRSV", "Aguayo Barreto Caballer Duarteza Espinola Ferreiro Galeanoz Humaita Insaurral Jarolin Ledesma Mbaracay Notario Ortigoza Pirayu Quinonez Riquelme Samaniego Tacuary Urunday Villarrica Yegros"),
    "bulgaria": ("ABDEGHIKLMNPRSTV", "Aprilski Balkandji Chavdarov Dragalev Elenkov Filipkov Garvanov Hadjiev Iskarov Kalofer Lozanski Maritsov Nestorov Orehov Pirinski Rodopov Slavchev Trakiev Uzunov Vitoshki Yavorov Zlatarski"),
    "netherlands": ("ABCDEFGHJKLMNPRTW", "Aardema Boogaert Coenraad Dijkzicht Elzinga Fokkema Grachtdijk Hoogland Ijsselstein Jongbloed Kuiperdal Leeuwenhoek Molenbeek Nieuwland Oosterbaan Polderman Roozendaal Schoonhoven Tulpenveld Van Vliet Waterman Zeedijk"),
    "belgium": ("ABCDEFGHJLMNPRTW", "Ardennois Boonaerts Claesen Dewaele Evrardin Fonteyne Goedhart Hautmont Janssegers Kortrijks Lambrechts Meulenaer Neerinckx Ooststroom Pirotte Quaghebeur Rosseels Stavelot Tervuren Verbrugghe Waterlot Yserbyt"),
    "south-korea": ("BCDGHIJKMNSTWY", "Ahn Bae Cha Do Eom Gil Han Im Jang Kang Ma Nam Oh Pyo Ryu Seo Tak Uh Wang Yeo Baek Jeon"),
    "mexico": ("ABCDEFGHIJLMNORSV", "Anahuac Barrientos Cardenal Escamilla Figueroa Guadarrama Huizar Izquierdo Jaramillo Lizarraga Montemayor Navarrete Orozco Pedraza Quezada Renteria Saldivar Tehuacan Uribarri Velarde Xochitl Zaragoza"),
    "germany": ("ABCDEFGHJKLMOPRSTU", "Ackermann Birkenfeld Dornbusch Eisenbach Falkenrath Grunewald Hohenfels Immergrun Jungblut Kaltenbach Lindenau Mohrenfeld Nachtigall Osterkamp Pfefferkorn Rosenthal Schwarzwald Tannenberg Uhlenbrock Voglsang Winterfeld Ziegenhals"),
    "usa": ("ABCDEGJKLMNPRSTW", "Abernathy Beauregard Calhoun Dockery Eastman Fairbanks Granger Hollister Ingram Jeffries Kincaid Lathrop Monroe Nakamura Ortega Pruitt Remington Stoddard Tillman Underwood Whitaker Yancey"),
    "yugoslavia": ("ABDGIJLMNPRSTVZ", "Avalski Brankovac Cvetanic Drinjanin Dunavac Fruskic Gavrilac Homoljac Jablanic Kosmajac Lazarevac Moravac Nisavic Obrenic Palisadic Resavac Sumadinac Tarabic Uzickic Vranjanac Zlatibor Takovac"),
    "iran": ("ABDEFGHJKMNPRSV", "Alvandi Bahrami Chamani Damavandi Ebtekar Farahmand Golestani Hafezi Iravani Jamshidi Kermanshah Lorestani Mehrabani Nowruzi Omidvar Parsa Qaemi Rostamian Sepehri Tabrizi Yazdani Zagrosi"),
    "romania": ("ABCDEFGHILMNOPRSTV", "Albulet Bucegi Carpatean Dobrogeanu Enescu Fagaras Grigorescu Haiducu Ionascu Jianu Lupulescu Moldoveanu Negoita Oltean Prahoveanu Rotaru Sihastru Transilvan Ursulescu Vrancean Zimbru Codreanu"),
    "colombia": ("ABCDEFGHJLMNOPRSV", "Arboleda Buenaventura Caicedonia Delgadillo Escarpeta Frailejon Guatavita Hinestroza Ibague Jaramar Londono Marulanda Neiva Orjuela Palomino Quimbaya Restrepo Sanclemente Tolima Urrego Villamizar Zipaquira"),
    "england": ("ABCDEGHIJKLMNPRSTW", "Ashdown Blackthorn Copperfield Dunstable Eversley Fairweather Greenhalgh Hawksworth Ilkeston Kingsnorth Larkspur Merriweather Netherfield Oakhurst Penhaligon Ravenscroft Silverwood Thornbury Wetherby Yelverton Applegarth Stonebridge"),
    "tunisia": ("ABCFHIJKLMNRSTWZ", "Ayachi Bouzidi Chaouachi Djerbi Elloumi Ferchichi Gafsi Hammami Jomaa Kairouani Laabidi Mahdoui Nefzaoui Oueslati Rekik Sfaxi Trabelsia Utiqui Werghi Zarzisi Zitouna Bizerti"),
    "argentina": ("ABCDEFGHIJLMNOPRSV", "Aconcagua Balvanera Caminito Dorrego Echague Fierro Gualeguay Hurlingham Iturraspe Jujeno Lavalleja Moreno Neuquen Olavarria Pampero Quilmes Rivadavia Santelmo Tandil Urquiza Vallejos Zarate"),
    "jamaica": ("ABCDEFGHJKLMNPRSTW", "Ainsworth Bogle Campbellton Delapenha Easington Flamstead Garveyson Hanover Irons Junor Kingsway Lionel Maroon Negrilman Oracabessa Portlander Rutherglen Spaldings Trelawny Upton Westmoor Yallahs"),
    "japan": ("ADEHIJKMNORSTWY", "Akizuki Asagiri Fujikawa Hayasaka Hoshino Izumida Kazehaya Kirishima Kurosawa Minazuki Nagareya Natsuki Otowa Sakuraba Shiranui Takigawa Tsukishiro Umezono Yamabuki Yukimura Arashi Hinode"),
    "croatia": ("ABDFGIJKLMNPRSTVZ", "Adrijanic Biokovic Cetinski Dalmatic Fortunic Galebic Hvaranin Istrijan Jelsic Korculan Lavandic Mosorac Neretvan Otocanin Plitvic Ravnokotar Slavonac Trogirac Uskokic Velebitic Zagorac Maslinic")}

FORMS = {"4-4-2": (4, 4, 2), "4-3-3": (4, 3, 3), "5-3-2": (5, 3, 2)}
KEYS = ["pace", "accel", "agility", "control", "passing", "shooting", "heading", "tackling", "positioning", "reactions", "stamina", "keeping"]
BIAS = {"GK": [-15, -10, 0, -12, -6, -30, -8, -25, 2, 4, 0, 7], "DEF": [0, 0, -1, -6, -2, -12, 6, 10, 3, 0, 1, -60],
        "MID": [0, 0, 2, 4, 6, -1, -4, 0, 2, 1, 4, -60], "FWD": [5, 5, 3, 4, -1, 9, 2, -16, 3, 2, 0, -60]}


def build_data():
    REN = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "wc98", "ui", "renames.json"), encoding="utf-8"))
    os.makedirs(os.path.join(NAT, "squads"), exist_ok=True)
    items, no = [], 1
    for gi in "ABCDEFGH":
        for nid in [k for k, v in N.items() if v[2] == gi]:
            name, code, grp, tier, ovr, (sh, tr, so, sk), away, gk, form = N[nid]
            ovr = round(58 + (ovr - 65) * .95)      # on the pitch: 58 (weakest side) .. 76 (strongest); the sticker tiers need room above
            def kit(a, b, c, d): return {"shirt": a, "trim": b, "shorts": c, "socks": d, "pattern": "solid"}
            away_trim = sh if sh != "#F4F4F4" else tr
            items.append({"id": nid, "slug": nid, "name": name, "short": code, "group": grp, "tier": tier, "rating": ovr, "formation": form, "first_sticker": no,
                          "kits": {"home": kit(sh, tr, so, sk), "away": kit(away, away_trim, so, sk), "keeper1": kit(gk, "#181818", "#181818", gk), "keeper2": kit(gk, "#181818", "#181818", gk)},
                          "badge": f"GameData/Nations/flags/{nid}.png", "badge_small": f"GameData/Nations/flags/{nid}.png"})
            ini, sur = NAMES[nid]; import re
            sur = re.findall(r"Van \S+|\S+", sur)
            assert len(sur) == 22 and len(set(sur)) == 22, (nid, len(sur))
            rng = random.Random(zlib.crc32(nid.encode())); order = sur[:]; rng.shuffle(order)
            # 22 men: 3 keepers, 7 defenders, 7 midfielders, 5 forwards; numbers 1..22, the first eleven first
            d, m, f = FORMS[form]
            roles = ["GK"] + ["DEF"] * d + ["MID"] * m + ["FWD"] * f + ["GK"] + ["DEF"] * (7 - d) + ["MID"] * (7 - m) + ["FWD"] * (5 - f) + ["GK"]
            star = {rng.choice([i for i in range(1, 11) if roles[i] == "FWD"]): 7, rng.choice([i for i in range(1, 11) if roles[i] == "MID"]): 6, rng.choice([i for i in range(1, 11) if roles[i] == "DEF"]): 3}
            pl = []
            for i, r in enumerate(roles):
                o = ovr + (star.get(i, 0) if i < 11 else -6) + rng.randint(-3, 3) - (4 if i == 21 else 0)
                st = {k: int(np.clip(round(o + b + rng.gauss(0, 4.5)), 5, 99)) for k, b in zip(KEYS, BIAS[r])}
                if r != "GK": st["keeping"] = rng.randint(3, 14)
                nm = f"{rng.choice(ini)}. {order[i]}"; nm = REN.get(nid, {}).get(nm, nm)      # v0.13: names too close to a real one (Tools/wc98/ui/renames.json)
                pl.append({"name": nm, "position": r, "age": rng.randint(19, 34), "number": i + 1, "nationality": name, "stats": st})
            json.dump({"club": nid, "formation": form, "players": pl}, open(os.path.join(NAT, "squads", nid + ".json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
            no += 22
    json.dump({"items": items}, open(os.path.join(NAT, "nations.json"), "w", encoding="utf-8"), indent=1)
    print("data:", len(items), "nations,", no - 1, "players")


# ---------------------------------------------------------------- sprites
CELL, FIG, FOOT = 208, 148, 16   # match atlas: the man is 148 texels tall, about the art's own pixel size; its half-size mip is the default camera at 1080p


def load(nid, kind): return np.array(Image.open(os.path.join(SRC, nid, kind + ".png")).convert("RGBA")).astype(np.float32)


def hexc(h): return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], np.float32)


def recolour(a, mask, shirt, away):
    """swap the shirt's own colour for the change colour on the kit pixels of the shirt, keeping folds, crest and trim"""
    out = a.copy(); yy, xx = np.mgrid[0:a.shape[0], 0:a.shape[1]]
    m = mask & (yy < 425) & (xx > 284) & (xx < 740) & (a[..., 3] > 0)      # the shirt and its sleeves, not the forearms
    L = lambda c: c @ np.array([.299, .587, .114], np.float32)
    rgb = a[..., :3]; mx = rgb.max(-1); mn = rgb.min(-1); sat = (mx - mn) / np.maximum(mx, 1)
    def hue(c):
        r, g, b = c[..., 0], c[..., 1], c[..., 2]; hi = c.max(-1); d = np.maximum(hi - c.min(-1), 1e-3)
        return 60 * np.where(hi == r, ((g - b) / d) % 6, np.where(hi == g, (b - r) / d + 2, (r - g) / d + 4))
    H = hue(rgb)
    def like(c):        # the same cloth in any light: by hue for a coloured shirt, bright and grey for a white one
        if c.max() - c.min() < 30: return (sat < .2) & (mx > 120)
        return (np.abs((H - hue(c) + 180) % 360 - 180) < 24) & (sat > .34) & (mx > 22)
    isS = m & like(shirt); isA = m & ~isS & like(away)
    ref = np.median(L(a[..., :3])[isS]) if isS.any() else 128.0
    k = np.clip(L(a[..., :3]) / max(ref, 1), .25, 1.35)
    def shade(c): return np.clip(c[None, None, :] * (np.clip(.45 + .55 * k, .55, 1.04) if L(c) > 150 else np.clip(k, .4, 1.3))[..., None], 0, 255)
    out[isS, :3] = shade(away)[isS]
    ink = shirt if abs(L(shirt) - L(away)) > 60 else np.array([24, 24, 28], np.float32)
    out[isA, :3] = np.clip(ink * .95, 0, 255)
    return out


def cell(a):
    im = Image.fromarray(a.astype(np.uint8), "RGBA"); b = (0, 54, 1024, 974)
    k = FIG / (b[3] - b[1]); pm = np.array(im.crop(b)).astype(np.float32); pm[..., :3] *= pm[..., 3:] / 255
    sm = [np.array(Image.fromarray(pm[..., i]).resize((round(1024 * k), FIG), Image.LANCZOS)) for i in range(4)]
    s = np.stack(sm, -1); al = np.clip(s[..., 3:], 1, 255); s[..., :3] = np.clip(s[..., :3] * 255 / al, 0, 255); s[..., 3] = np.where(s[..., 3] > 110, 255, 0)
    c = np.zeros((CELL, CELL, 4), np.uint8); w = s.shape[1]; x = (CELL - w) // 2; y = CELL - FOOT - FIG
    c[y:y + FIG, x:x + w] = s.astype(np.uint8)
    return c


def build_sprites():
    for d in (SPR, os.path.join(NAT, "figures"), os.path.join(NAT, "busts")): os.makedirs(d, exist_ok=True)
    ids = sorted(N)
    st = np.stack([load(i, "player") for i in ids]); mask = (st[..., :3].std(axis=0).max(-1) > 26)   # kit = what differs between nations
    for i, nid in enumerate(ids):
        home = hexc(N[nid][5][0]); away = hexc(N[nid][6])
        art = {"player": st[i], "keeper": load(nid, "keeper")}
        art["away"] = recolour(st[i], mask, home, away)
        for kind, a in art.items():
            Image.fromarray(cell(a), "RGBA").save(os.path.join(SPR, f"{nid}_{kind}.png"), optimize=True)
            json.dump({"id": f"W98/{nid}_{kind}", "kind": "keeper" if kind == "keeper" else "outfield", "cell": CELL, "kit_keyed": False, "texels": FIG / 64, "static": True,
                       "pivot": [CELL // 2, CELL - FOOT], "size": [CELL, CELL], "atlas": f"GameData/Sprites/W98/{nid}_{kind}.png", "frames": {"south/idle": [0, 0]}}, open(os.path.join(SPR, f"{nid}_{kind}.json"), "w"))
            im = Image.fromarray(a.astype(np.uint8), "RGBA").crop((0, 40, 1024, 988)); im.resize((605, 560), Image.LANCZOS).save(os.path.join(NAT, "figures", f"{nid}_{kind}.png"), optimize=True)
            if kind != "away": Image.fromarray(a.astype(np.uint8), "RGBA").crop((292, 40, 732, 400)).save(os.path.join(NAT, "busts", f"{nid}_{kind}.png"), optimize=True)
    print("sprites:", len(ids) * 3)


if __name__ == "__main__":
    a = sys.argv[1:] or ["data", "sprites"]
    if "data" in a: build_data()
    if "sprites" in a: build_sprites()
