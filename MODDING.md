# Modding

Every club name, short code, city, ground, kit colour, badge, league name and emblem, and every player in the starting squads can be changed. You don't need to rebuild anything: put your files in the **Mods** folder and restart the game.

## Where the Mods folder is

| How you run the game | Mods folder |
|---|---|
| The packaged game (the zip) | `Mods\` next to `ProperFootball.exe` |
| From the Unreal project (editor or `Tools/ue/run_game.sh`) | `<project>\Mods\` (next to `ProperFootball.uproject`) |
| Any build, launched with `-pfmods=D:\MyMods` | the folder you give |

The game writes the folder it uses to its log (`PF mods folder: ...`). The packaged game ships an empty `Mods` folder, with examples in `Mods\_examples` (the game never reads `_examples`).

## Folder layout

```
Mods\
  clubs.json            changes to clubs (only the clubs and fields you list)
  leagues.json          league names and emblems
  Badges\C001.png       a new badge for club C001 (one file per club you change)
  Leagues\L1.png        a new emblem for league L1 (L1 = top tier .. L4 = fourth tier)
  Squads\C001.json      a new starting squad for club C001 (replaces that club's whole squad)
```

Everything is optional. A file you leave out keeps the shipped data. Clubs are matched by their **id** (`C001` to `C092`; the full list is at the end of this guide).

The shipped files to copy from:
- packaged game: `ProperFootball\GameData\Clubs\clubs.json`, `ProperFootball\GameData\Squads\C0NN.json`, `ProperFootball\GameData\Leagues\leagues.json`
- project: the same paths under the project folder.

Don't edit the shipped files themselves: copy what you need into `Mods`.

## BONJOUR FOOTBALL 98: the editor (the easy way, v0.13)

**EDITOR** in the main menu changes any of the 32 nations, 704 players and 704 stickers while you look at them:

| What | What you can change |
|---|---|
| Nation | name, code, formation, flag picture, crest picture, both kits (shirt, trim, shorts, socks, pattern) |
| Player | name, name on the shirt, number, position, age, twelve ratings, portrait |
| Sticker | picture, text, print (each version's own, or always the same one), background colour |

- Left / right steps a value; Enter (A) types a name or a colour. Every step is saved at once.
- Changes show in menus, squads, packs, the album, the line-ups, the match score board and name plates. An edited kit colours the kit pictures, the stickers' shirt numbers and the figures in the match. A figure is recoloured by machine, so keep to clear, plain colours. The portrait on a sticker is a picture: it keeps the shirt it was drawn in.
- **Reset** a player, sticker or nation in its own list, or everything in the editor's first list. Press twice; a full reset keeps your old changes in `edits_before.json`.
- **Export** writes one file with all your changes and pictures in it. **Import** reads such a file and replaces your changes (a copy is kept).

### Where it is kept

| How you run the game | The editor's folder |
|---|---|
| The packaged game | `%LOCALAPPDATA%\ProperFootball\Saved\Coupe98` |
| From the Unreal project | `<project>\Saved\Coupe98` |
| Any build, launched with `-pfedits=D:\MyEdits` | the folder you give |

EDITOR, OPEN THE FOLDER opens it. It is outside the game's own files, so a new version of the game leaves it alone.

```
Coupe98\
  edits.json         your changes
  edits_before.json  what they were before the last import or full reset
  Images\            put your pictures here: .png or .jpg, 32 to 2048 pixels a side, at most 20 MB
  Shared\            exported files, and files from friends to import
```

### The mod file (the same format by hand)

`edits.json`, an exported file, and a hand-made `Mods\coupe98.json` (pictures in `Mods\Images\`) all have the same form. The game lays them over its own data in this order: shipped, `Mods\Nations` and `Mods\Portraits` (below), `Mods\coupe98.json`, the editor's changes. Give only what you change:

```json
{
  "format": "coupe98-mod",
  "version": 1,
  "nations": {
    "france": {
      "name": "France", "short": "FRA", "formation": "4-3-3", "flag": "my_flag.png", "crest": "my_crest.png",
      "kits": { "home": { "shirt": "#2048C8", "trim": "#F4F4F4", "shorts": "#F4F4F4", "socks": "#D42430", "pattern": "solid" } },
      "players": {
        "10": { "name": "S. Navarre", "shirt": "NAVARRE", "number": 10, "position": "FWD", "age": 26, "portrait": "navarre.png",
                "stats": { "pace": 84, "shooting": 90 } }
      }
    }
  },
  "stickers": { "france_10": { "picture": "navarre2.png", "caption": "NAVARRE", "frame": 3, "back": "#1F3FB8" } }
}
```

- Nation ids are the file names in `GameData\Nations\squads`; players and stickers go by squad place, 1 to 22.
- `name` up to 32 characters (a nation's up to 24), `short` 2 to 4, `shirt` up to 30, `number` 1 to 99, ratings 1 to 99 (pace, accel, agility, control, passing, shooting, heading, tackling, positioning, reactions, stamina, keeping), `position` GK, DEF, MID or FWD, `pattern` solid, vertical, hoops or halves, `frame` 0 (White) to 7 (Legend) or -1 for each version's own.
- Pictures are plain file names in the Images folder beside the file. Paths, drives and web addresses are refused. A portrait looks best at 280 x 420 pixels or the same shape, transparent, head in the middle.
- A bad value is left out and logged; a broken file or picture is ignored. Neither stops the game.

### Whole squads and portraits as separate files (v0.12, still works)

- **Squads:** copy `GameData/Nations/squads/<nation>.json` to `Mods/Nations/<nation>.json` and edit it. Keep 22 players: the album has 22 places a nation. The shipped names are invented.
- **Portraits:** put `<nation>_<place>.png` in `Mods/Portraits/`.

The club files described below belong to the club career, which is no longer in the menu.

## clubs.json

A list of clubs under `"clubs"`. Give the `id` and only the fields you want to change:

```json
{
  "clubs": [
    {
      "id": "C001",
      "name": "Hollowbridge Athletic",
      "short": "HBA",
      "city": "Hollowbridge",
      "stadium_name": "Kestrel Park",
      "tier": 5,
      "league": 1,
      "badge": "my_badge.png",
      "kits": {
        "home":    { "shirt": "#C8102E", "trim": "#FFFFFF", "shorts": "#FFFFFF", "socks": "#C8102E", "pattern": "solid" },
        "away":    { "shirt": "#FFD100", "trim": "#1D428A", "shorts": "#1D428A", "socks": "#FFD100", "pattern": "vertical" },
        "keeper1": { "shirt": "#2E8B3A" },
        "keeper2": { "shirt": "#F2C024", "shorts": "#1A1E28" }
      }
    },
    { "id": "C092", "name": "Stroudwick Town" }
  ]
}
```

| Field | What it is | Allowed |
|---|---|---|
| `id` | which club (required) | `C001` .. `C092` |
| `name` | the club's name everywhere in the game | 1 to 32 characters |
| `short` | the code on the score bar | 2 to 4 characters (shown in capitals) |
| `city` | the club's town (career CLUB screen) | 1 to 32 characters |
| `stadium_name` | the ground's name (career CLUB screen) | 1 to 32 characters |
| `tier` | the club's stature: sets player quality, money and expectations | 1 (small) to 5 (elite) |
| `league` | the league a **new** career starts it in | 1 (top) to 4 |
| `badge` | a PNG in `Mods\Badges\` (or a full path) | see Badges |
| `kits` | `home`, `away`, `keeper1`, `keeper2`; each may give `shirt`, `trim`, `shorts`, `socks`, `pattern` | colours as `#RRGGBB`; pattern `solid`, `vertical` (stripes), `hoops` or `halves` |

Notes:
- **Kit colours** are 6-digit hex codes like `#C8102E` (red) or `#FFFFFF` (white); the `#` is optional. `trim` is the collar, cuffs and the second colour of stripes, hoops and halves. Any kit field you leave out keeps its shipped value.
- **Clashes** are handled for you: if the away side's shirts are too close to the home side's, it changes to its away kit (or a plain change kit), and a keeper changes to `keeper2`.
- **Moving clubs between leagues**: each league must end up with 4 to 24 clubs. If one wouldn't, the game ignores every `league` change (and says so in the log). Keep the 20/24/24/24 sizes for the normal 3-3-4 promotion and relegation. Changes apply to new careers.
- The stadium art itself (the painted ground and crowd) can't be changed yet; `stadium_name` only renames it.

## Badges and emblems

- **Format:** PNG with a transparent background (RGBA).
- **Size:** square, **256 x 256 pixels recommended**. Anything from 32 x 32 to 1024 x 1024 is accepted; it must be square (within 5%).
- **How it is drawn:** scaled to fit a square box: about 256 px on the career "new manager" screen, smaller (about 40 to 80 px) on the score bar, tables and menus. Keep the design bold and readable when small, and fill most of the square (a few pixels of transparent margin is enough).
- **Club badge:** save it as `Mods\Badges\C001.png` (the club's id) and it is used automatically, or name it anything and point to it with `"badge"` in `clubs.json`.
- **League emblem:** `Mods\Leagues\L1.png` .. `L4.png` (shown on the career league tables), or `"emblem"` in `leagues.json`.
- A file that is missing, not a PNG, the wrong size or not square is ignored and the shipped badge is kept (the log says why).

## leagues.json

```json
{
  "leagues": [
    { "id": "L1", "name": "The Top Flight", "short": "TOP" },
    { "id": "L4", "name": "The Basement", "short": "BASE", "emblem": "basement.png" }
  ]
}
```

`id` is `L1` (top) to `L4`; `name` 1 to 32 characters; `short` 1 to 6; `emblem` a PNG in `Mods\Leagues\`.

## Starting squads (career)

When you start a career you choose:
1. **STARTING SQUADS**: every club starts with its own squad, from `Mods\Squads\<id>.json` if you made one, else the shipped `GameData\Squads\<id>.json`.
2. **RANDOM REGENS**: every player is generated at random, with random ratings around the club's level.

Either way the career is endless: players age, develop and retire, and each club's academy brings new regens through every summer.

A squad file is the whole squad of one club. Copy the shipped one and edit it:

```json
{
  "club": "C001",
  "formation": "4-3-3",
  "players": [
    { "name": "J. Bloggs", "position": "GK", "age": 29, "number": 1, "nationality": "England", "overall": 82 },
    { "name": "A. Entwistle", "position": "DEF", "age": 24, "number": 2, "nationality": "England", "potential": 80,
      "stats": { "pace": 74, "accel": 70, "agility": 68, "control": 66, "passing": 70, "shooting": 45,
                 "heading": 77, "tackling": 81, "positioning": 75, "reactions": 72, "stamina": 79, "keeping": 8 } }
  ]
}
```

| Field | What it is | Allowed |
|---|---|---|
| `formation` | the club's formation | `4-4-2`, `4-3-3`, `5-3-2` |
| `name` | as shown in the game (the short form `J. Bloggs` fits best) | 1 to 32 characters (required) |
| `position` | `GK`, `DEF`, `MID` or `FWD` (also `ST`, `CB`, `CM`, ...) | required |
| `age` | age at the start of the career | 15 to 45 |
| `number` | shirt number (0 or missing = the next free number) | 0 to 99 |
| `nationality` | `England`, `Scotland & Ireland`, `Western Europe`, `Southern Europe`, `Eastern Europe`, `Scandinavia`, `West Africa`, `North Africa`, `South America`, `North America`, `Asia`, `Oceania` | anything else counts as England |
| `potential` | how good he can become | 1 to 99 (missing: the game decides from his age) |
| `overall` | a quick rating: his stats are rolled around it | 1 to 99 |
| `stats` | his twelve ratings (any you leave out are rolled) | each 1 to 99 |

How ratings work:
- Give `stats` to set a player exactly, or delete `stats` and give `overall` to rate him quickly (the stats are made around it, the same every time for that name and club). If you give both, the stats you list are used as they are and `overall` only fills in the ones you left out.
- Ratings: about 75 to 85 is top-flight first team, 65 to 70 second tier, 55 to 60 third tier, 48 to 52 fourth tier.
- `keeping` matters only for goalkeepers.

Rules: at least **11 valid players including a goalkeeper**, at most 40. A player with no name or a bad position is skipped. If the file can't be read (a JSON mistake) or has too few players, the game uses the shipped squad for that club and says so in the log. Too few players in a position are topped up with generated ones. Squad files are read when a career starts. They don't change a career that's already running.

## Resetting

- **One change:** delete that club's entry from `Mods\clubs.json`, or its file from `Mods\Badges` or `Mods\Squads`.
- **Everything:** empty or delete the `Mods` folder.

Restart the game afterwards. A saved career picks up your current names, badges, kits, cities and grounds when it loads. Its players are its own.

## When something doesn't work

Run the game from the project (or a Development build) and look in its log (`Saved\Logs`): every ignored value has a line starting `PF mod` or `PF squad` that says what was wrong. The game never stops on a bad mod file. It ignores the bad value and keeps the shipped one. Common mistakes:
- a missing comma between entries, or a comma after the last one;
- straight quotes only (`"`), not curly ones;
- colours need all six hex digits (`#FFFFFF`, not `#FFF`).

A JSON checker (any "JSON validator" website or editor) finds these quickly.

## Club ids

| id | club | short | league | tier |
|---|---|---|---|---|
| C001 | North London Red | NLR | Premier Division | 5 |
| C002 | West Midlands Claret | WMC | Premier Division | 4 |
| C003 | South Coast Cherries | SCC | Premier Division | 3 |
| C004 | West London Bees | WLB | Premier Division | 3 |
| C005 | Sussex Coast Blue | SCB | Premier Division | 4 |
| C006 | West London Royal | WLR | Premier Division | 5 |
| C007 | South London Eagles | SLE | Premier Division | 3 |
| C008 | Mersey Royal | MRO | Premier Division | 4 |
| C009 | Thames Cottagers | TCO | Premier Division | 3 |
| C010 | West Yorkshire White | WYW | Premier Division | 4 |
| C011 | Mersey Reds | MRE | Premier Division | 5 |
| C012 | Manchester Sky | MSK | Premier Division | 5 |
| C013 | Manchester Red | MAR | Premier Division | 4 |
| C014 | Tyne Stripes | TST | Premier Division | 4 |
| C015 | Trent Forest | TFO | Premier Division | 4 |
| C016 | Wearside Stripes | WST | Premier Division | 3 |
| C017 | North London Lily | NLL | Premier Division | 4 |
| C018 | East London Irons | ELI | Premier Division | 4 |
| C019 | Black Country Gold | BCG | Premier Division | 3 |
| C020 | Lancashire Claret | LCL | Premier Division | 3 |
| C021 | Midlands Royal | MIR | The Championship | 3 |
| C022 | Lancashire Halves | LHA | The Championship | 3 |
| C023 | Avon Robins | ARO | The Championship | 3 |
| C024 | South East Addicks | SEA | The Championship | 2 |
| C025 | Midlands Sky | MIS | The Championship | 3 |
| C026 | East Midlands White | EMW | The Championship | 3 |
| C027 | Humber Amber | HAM | The Championship | 3 |
| C028 | Suffolk Blues | SBL | The Championship | 3 |
| C029 | East Midlands Gold | EMG | The Championship | 4 |
| C030 | Teesside Red | TRE | The Championship | 3 |
| C031 | Docklands Navy | DNA | The Championship | 3 |
| C032 | Norfolk Yellow | NYE | The Championship | 3 |
| C033 | Thames Yellow | TYE | The Championship | 2 |
| C034 | Solent Navy | SNA | The Championship | 3 |
| C035 | Lancashire Lily | LLI | The Championship | 3 |
| C036 | West London Hoops | WLH | The Championship | 3 |
| C037 | Steel City Red | SCR | The Championship | 3 |
| C038 | Steel City Blue | SCI | The Championship | 3 |
| C039 | Solent Stripes | SST | The Championship | 4 |
| C040 | Potteries Stripes | PST | The Championship | 3 |
| C041 | South Wales White | SWW | The Championship | 3 |
| C042 | Hertfordshire Gold | HGO | The Championship | 3 |
| C043 | Black Country Stripes | BCS | The Championship | 3 |
| C044 | North Wales Red | NWR | The Championship | 2 |
| C045 | South Yorkshire Red | SYR | League One | 2 |
| C046 | Fylde Coast Tangerine | FCT | League One | 2 |
| C047 | Lancashire Trotters | LTR | League One | 3 |
| C048 | West Yorkshire Claret | WYC | League One | 2 |
| C049 | Staffordshire Gold | SGO | League One | 1 |
| C050 | South Wales Blue | SWB | League One | 3 |
| C051 | Yorkshire Hoops | YHO | League One | 2 |
| C052 | Devon Red | DRE | League One | 2 |
| C053 | West Yorkshire Blue | WYB | League One | 3 |
| C054 | East London Red | ELR | League One | 2 |
| C055 | Lincolnshire Red | LRE | League One | 2 |
| C056 | Bedfordshire Orange | BOR | League One | 3 |
| C057 | Nottinghamshire Gold | NGO | League One | 2 |
| C058 | Midlands Claret | MCL | League One | 2 |
| C059 | Fenland Royal | FRO | League One | 2 |
| C060 | Devon Emerald | DEM | League One | 2 |
| C061 | Potteries Black | PBL | League One | 2 |
| C062 | Berkshire Royal | BRO | League One | 2 |
| C063 | Yorkshire Millers | YMI | League One | 2 |
| C064 | Hertfordshire Red | HRE | League One | 1 |
| C065 | Cheshire Royal | CRO | League One | 2 |
| C066 | Lancashire Blue | LBL | League One | 2 |
| C067 | South London Dons | SLD | League One | 2 |
| C068 | Chilterns Quarters | CQU | League One | 2 |
| C069 | Lancashire Red | LAR | League Two | 1 |
| C070 | Cumbria Blue | CBL | League Two | 1 |
| C071 | Bristol Quarters | BQU | League Two | 2 |
| C072 | Kent Ravens | KRA | League Two | 1 |
| C073 | Cambridgeshire Amber | CAM | League Two | 1 |
| C074 | Gloucester Red | GRE | League Two | 1 |
| C075 | Derbyshire Spire | DSP | League Two | 2 |
| C076 | Essex Stripes | EST | League Two | 1 |
| C077 | Sussex Red | SRE | League Two | 1 |
| C078 | Cheshire Red | CRE | League Two | 1 |
| C079 | Fylde Red | FRE | League Two | 1 |
| C080 | Medway Blue | MBL | League Two | 1 |
| C081 | Humber Stripes | HST | League Two | 2 |
| C082 | Yorkshire Sulphur | YSU | League Two | 1 |
| C083 | Buckingham White | BWH | League Two | 2 |
| C084 | Gwent Amber | GAM | League Two | 1 |
| C085 | Trent Magpies | TMA | League Two | 2 |
| C086 | Lancashire Owls | LOW | League Two | 2 |
| C087 | Greater Manc Red | GMR | League Two | 1 |
| C088 | Shropshire Blue | SHB | League Two | 1 |
| C089 | Wiltshire Red | WRE | League Two | 2 |
| C090 | Wirral White | WWH | League Two | 2 |
| C091 | Midlands Saddlers | MSA | League Two | 1 |
| C092 | Cotswold Forest | CFO | League Two | 1 |
