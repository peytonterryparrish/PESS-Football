# COUPE 98 (working title)

Arcade football in the summer of 1998, in Unreal Engine 5.8: 32 nations, a close diagonal camera, pixel art, fast play. Single player, offline. (The project and the exe are still called ProperFootball.)

- **Coupe:** take a nation through the groups, the knockout rounds and penalties to the cup.
- **Play Now:** any of the 32 nations against any other, on ten grounds, in three lights and five kinds of weather.
- **My Nation:** build one side from every nation's players. Win francs on the pitch, buy packs, collect stickers in eight tiers from White to Legend. Pick your eleven on a 3D pixel pitch in a stadium painted in your nation's colours: pick a sticker up and drop it on another place.
- **Sticker album:** 704 players, 22 from each nation, each with his own portrait, eight versions of each.
- **Editor:** change any nation, player or sticker in the game, and share it as one file (see `MODDING.md`).

The ball follows real football physics: it skids, then rolls and always stops; how far it goes follows how hard it was struck; rain makes the pitch slick and snow heavy. A poor passer's ball arrives short, long or off line, and his team-mate has to move to meet it.

Player figures are the owner's 1998 sprites, animated with the 137 takes the owner approved: walking, jogging, running, sprinting, dribbling, every kind of pass and shot, headers, volleys, tackles, throw-ins, celebrations and a keeper's whole repertoire of dives and saves, in eight directions. They are drawn in the France kit and recoloured to each nation's kit when a match loads (`-pfstill` shows the old still figures).

## Running it

Requirements: Unreal Engine 5.8 (source build at `D:\Epic Games\UE_5.8`), Visual Studio 2022, Python 3 with Pillow and NumPy, Git LFS.

```
bash Tools/ue/build.sh                  # build the game module
bash Tools/ue/run_game.sh               # play (windowed 1920x1080)
bash Tools/ue/run_game.sh -pfmatch      # straight into a friendly
bash Tools/ue/run_game.sh -pfnationtest -nullrhi   # headless: packs, odds, squads, kit clashes
bash Tools/ue/run_game.sh -pfedittest -pfedits=<empty folder>   # the edit layer: edit, save, reload, export, reset, import, bad files
bash Tools/ue/run_game.sh -pfcuptest     # 400 whole cups
bash Tools/ue/run_game.sh -pfballtest    # ball physics against the study's numbers, and the pass error spread
bash Tools/ue/run_game.sh -pfanimtest    # every approved take in every nation's sets, all directions
python -I Tools/coupe/build_anims.py     # the approved takes (ArtWork/wc98/approved) into the match atlases
python Tools/wc98/ui/squad_mockups.py <dir>   # the 15 mock-ups of the 3D team screen
bash Tools/ue/run_game.sh -pfmenushots   # a screenshot of every screen (-pfmenuonly=a,b for some)
python Tools/wc98/ui/build_ui98.py       # the 1998 interface kit from the owner's sheets (portraits.py: the stickers' faces; catalog.py: what became of every sheet)
python -I Tools/coupe/build_nations.py   # rebuild squads and sprites (also flags.py, build_ui.py, fans.py)
```

Controls (pad first, keyboard fallback):

| | Pad | Keyboard |
|---|---|---|
| Move | Left stick / d-pad | WASD / arrows |
| Short pass / select (defending: switch player) | A | J / Enter |
| Shoot, hold for power (defending: slide tackle) / back | B | L / Backspace |
| Cross (lofted pass outside the attacking third; defending: tackle) | X | K |
| Through ball (defending: tackle) | Y | I |
| Chip shot | LB + B | Q + L |
| Switch player | LB | Q |
| Skill moves: feint left / step-over and knock right | Right stick flick left / right | Z / C |
| Aftertouch curl (just after a shot, cross or chip) | Left stick across the ball's flight | WASD |
| Sprint | RT | Shift |
| Pause | Start | Esc / P |

Menus also take the mouse: point, click, wheel, right click for back.

Your keeper is yours when he has the ball. In his hands he can carry it anywhere in his area: A throws it to the team-mate you point at, X throws it long, Y rolls it out, and B kicks it out of his hands. At throw-ins, rings mark your three nearest team-mates. Point at one and press A.

Options has music, effects, half length, twelve cameras and the game speed.

### v0.17 switches

The v0.17 work is on with no switch: the 1998 screens (ui2), each nation's own kit (kits2), skin and hair per man (looks), the new heads (heads), the keeper walking with the ball, A or C per nation (gkhold), the redrawn dives (gkdive2), the crowd facing the pitch (fans2) and the keeper's seven new moves (gkmoves). For tests and A/B each one has its old way back:

| Switch | Old way |
|---|---|
| `-pfnoui2` | the screens before v0.17 |
| `-pfnokits2` | the recoloured France kit |
| `-pfnolooks` | every man with the France skin and hair |
| `-pfnoheads` | the drawn heads |
| `-pfnogkhold` | the approved keeper walk (`-pfgkhold=<letters>` picks other candidates) |
| `-pfnogkdive2` | the approved dives |
| `-pfnofans2` | the old crowd |
| `-pfnogkmoves` | the keeper stands still for a low catch, a gather, a punt, a roll, a throw, a smother and a goal against |
| `-pfv016` | all of the above at once |
| `-pfoldgkmotion` | the keeper's movement before v0.17 (no hand-over fix, no planted foot) |

## Where things are

| Path | What |
|---|---|
| `Source/ProperFootball/` | C++: match engine (`PFMatch`), sprites (`PFSprites`), world data (`PFWorld`), career model and sim (`PFCareerData`), screens (`PFFlow`, `PFCareer`) |
| `ArtSource/Packs/` | The owner's art packs, untouched (stadiums, idles, badges, UI, backgrounds, balls) |
| `Tools/pixellab/` | PixelLab client, pose library, production runner |
| `Tools/pipeline/` | Data build, atlas build + QA, contact sheets |
| `Tools/ue/` | Build, run, and editor-asset scripts |
| `GameData/` | Generated game data read at run time (sprite atlases, clubs, fonts, badges) |
| `ArtWork/` | Raw PixelLab output, QA reports, contact sheets |
| `docs/DESIGN.md` | The source of truth for design and pipeline decisions |

See `CHANGELOG.md` for versions.
