# COUPE 98 (working title)

Arcade football in the summer of 1998, in Unreal Engine 5.8: 32 nations, a close diagonal camera, pixel art, fast play. Single player, offline. (The project and the exe are still called ProperFootball.)

- **Play Now:** any of the 32 nations against any other.
- **My Nation:** build one side from every nation's players. Win francs on the pitch, buy packs, collect stickers in eight tiers from Blanc to Légende.
- **Sticker album:** 704 players, 22 from each nation, eight versions of each.

Player figures are the owner's 1998 sprites. They stand still on purpose: each animation goes into the match only when the owner has approved it.

## Running it

Requirements: Unreal Engine 5.8 (source build at `D:\Epic Games\UE_5.8`), Visual Studio 2022, Python 3 with Pillow and NumPy, Git LFS.

```
bash Tools/ue/build.sh                  # build the game module
bash Tools/ue/run_game.sh               # play (windowed 1920x1080)
bash Tools/ue/run_game.sh -pfmatch      # straight into a friendly
bash Tools/ue/run_game.sh -pfnationtest -nullrhi   # headless: packs, odds, squads, kit clashes
bash Tools/ue/run_game.sh -pfmenushots   # a screenshot of every screen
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

Your keeper is yours when he has the ball. In his hands he can carry it anywhere in his area: A throws it to the team-mate you point at, X throws it long, Y rolls it out, and B kicks it out of his hands. At throw-ins, rings mark your three nearest team-mates. Point at one and press A.

Options has music, effects, half length and camera distance (near / medium / far).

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
