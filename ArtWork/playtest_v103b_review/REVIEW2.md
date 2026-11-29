# Play test v1.0.3c re-review (fixed build)

## Input and method

**Input:** `Saved/playtest_v103c/` has three matches with clips:

| match | label below | clips |
|---|---|---|
| 01 Sunderland v Leeds United | c01 | 15 |
| 02 Chelsea v Arsenal | c02 | 15 |
| 05 Manchester City v Aston Villa | c05 | 14 |

- Matches 03 (Everton v Newcastle United) and 04 (Millwall v Norwich City) have no clips in `playtest_v103c/`.
- The re-run folder `playtest_v103c_r/01_everton_newcastle-united/` was still empty when I finished, so both are left out.

**Method:** the same as the first review.
- A per-match overview of all stills: `sheets2/c0N_overview.png`.
- A 4x3 contact sheet for every clip: `sheets2/c0N_c<clip>_4x3.png`.
- Player mosaics of every on-pitch player in every still, 380 crops in all: `sheets2/c0N_players_*.png`.
- Full-size 4x crops of anything I needed to look at closely: `crops2/`.

**What this set cannot verify:**
- **No live goal celebration.** All 5 goals fall between clips or are only seen as replays. That leaves the celebration, the score-update timing and the score-card size untested.
- **No kit clash with the referee.** Sunderland played in their home stripes.
- **Several clubs are missing:** Leeds and Arsenal are here, but Newcastle, Liverpool, Norwich, West Ham and Blackburn are not. That leaves a few per-club sprite rows untested.

These rows are marked **NOT TESTED** below.

## Status of every row from REVIEW.md

| id | v1.0.3b problem | status | evidence (v1.0.3c) |
|---|---|---|---|
| S01 | Camera-facing run/jog (a150-a210): big round head, eyes as a "sunglasses" band, chunky body | **STILL THERE** (a150-a210). a030/a060 look fine. | c02/006 still @1135,198 and c02/013 @1372,446: Chelsea players facing the camera still have a solid dark eye band. c05/012 @978,362 (City) is milder. Crops: `crops2/c02_c006_1135_198.png`, `crops2/c02_c013_1372_446.png`, `crops2/c05_c012_978_362.png`. |
| S02 | Bulky red EWP player, off proportions | NOT TESTED (club not in set) | No out-of-proportion bodies among the 380 player crops. |
| S03 | Dejection pose renders the shirt maroon | NOT TESTED | No dejection pose was captured (no live goals). |
| S04 | Pink colour-key leak on the white Leeds kit | **FIXED** | About 70 Leeds crops in match 01 (e.g. c01/002 @150,419, c01/011 @917,533, c01/009 @828,899) show clean white with no pink. Crop: `crops2/c01_c009_828_899.png`. |
| S05 | Black kit renders as a flat silhouette | NOT TESTED | No black-kitted team in this set. |
| S06 | Norwich lemon-yellow take | NOT TESTED | Norwich is not in the captured matches. |
| S07 | Blackburn halves kit swaps sides on mirrored directions | NOT TESTED | Blackburn is not in set. |
| S08 | Referee floats 15-20 px above his shadow | **FIXED** | Running and standing refs now stand on their shadows: c01/008 @1854,751, c02/000 @377,446, c01/000 @285,482, c02/014 @1657,430. Crops: `crops2/c01_c008_1854_751.png`, `crops2/c02_c000_377_446.png`. |
| S09 | Feet-first slide: soft, resampled, no outline | **IMPROVED** | c01/002 @1113,611: the Sunderland slide is now crisp pixel art with an outline and the right scale. It still has the pale fleck pixels around it. Crop: `crops2/c01_c002_1113_611.png`. |
| S10 | Cartoon heads on players walking toward the camera | **IMPROVED** | West Ham is not in set. Elsewhere it is mostly gone, but Arsenal at c02/010 @838,507 still has an oversized hair mass on its camera-facing frame. Crop: `crops2/c02_c010_838_507.png`. |
| S11 | White socks: one leg reads grey | **STILL THERE** | c01/000 @1191,501 (Leeds, far leg grey), c01/012 @1143,609, and City's white shorts and socks at c05/010 @1025,453. Crop: `crops2/c01_c000_1191_501.png`. |
| S12 | Camera-facing idle with the sunglasses eye band | **STILL THERE** | c02/006 @1135,198 (Chelsea, standing) and c02/013 @1372,446. Same root cause as S01. |
| S13 | Arsenal shirt renders dark maroon instead of red | **STILL THERE** | c02/000 @1277,383, c02/010 @1542,54, c02/014 @75,320: Arsenal still read maroon/brown. Crop: `crops2/c02_c000_1277_383.png`. |
| E01 | Referee kit clashes with a black kit (Sunderland) | NOT TESTED | Sunderland wore red and white stripes here, so the referee switch never triggered. The referee stayed black throughout and nothing clashed with him. |
| E02 | Score has no backing plate and is unreadable over ad boards | **FIXED** | A dark rounded plate sits behind crests and score in every clip. It stays readable over the boards at c01/001 and c01/003. Crop: `crops2/c01_c001_hud.png`. |
| E03 | Tiny shared name pool; same surname on both teams | **IMPROVED** | I found no same-surname pairs within a match. Surnames still repeat across clubs: Birtwistle (c01 and c02), Kowalski (c02 Arsenal and c05 Villa), Jowett, Cottam, Ackerley and Adeyemi (c02 and c05). Danbury, Pickering and Mensah also carry over from v1.0.3b. |
| E04 | Keeper pops upright from a dive in one frame | **FIXED** | c02/009 (replay) f06→f16: the keeper dives, lands and lies for about 0.8 s before rising. c05/008 f10→f22 shows the same after the "SAVE". There is no pop and the shadow stays under him. Sheets: `sheets2/c02_c009_4x3.png`, `sheets2/c05_c008_4x3.png`. |
| E05 | Flat goal celebrations | NOT TESTED | No live goal was captured. The c01 goals at 1-0 and 2-0, and the c02 goals at 1-0 and 1-1, all fall between clips or appear only in replays. |
| E06 | Goal banner shows the old score; HUD updates late | NOT TESTED | No live goal banner was captured. In replays (c02/009, c01/000) the HUD already shows the new score. |
| E07 | Keeper missing from goal during an attack | **FIXED** (in what I could see) | In every goalmouth shot the keeper is on or near the line: c01/003, c02/009, c05/008, c01/001. |
| E08 | Camera whip-pans on long balls | **IMPROVED** | In c01/003, c01/004, c05/008 and c02/009 the camera moves at most about 30-40 px per frame (half size), and I saw no one-frame jumps. I did not measure it on a long switch of play. |
| E09 | Sparse, static play off the ball; statue restarts | **IMPROVED** | 8-14 players are in shot in open play, and more of them are moving or pressing the ball (c01/003, c01/004, c02/005, c05/010). At the c05/008 free kick the players reset and the kick is taken in under 0.5 s. |
| E10 | Countdown mm:ss against minute banners; no added-time cue | **IMPROVED** | A minute tag now sits under the clock (27', 59'), with added time shown as 45+1' and 90+1' (c02/006, c01/014). The mm:ss countdown is still shown above it, so there are two clocks (see N03). |
| E11 | Big goal numerals cover the goalmouth | NOT TESTED | No live goal card was captured. |
| E12 | Bottom HUD bar covers about 9% of the pitch; faint minimap | **STILL THERE** | Players are washed out under the bar at c01/009 @743,911, c02/012 @619,417 and c05/000 @813,947. The minimap is unchanged. |
| E13 | Replays hide the score | **FIXED** | The score plate is visible during replays (c01/000, c02/002, c02/009). |

**Tally:**

| status | count | rows |
|---|---|---|
| FIXED | 6 | S04, S08, E02, E04, E07, E13 |
| IMPROVED | 6 | S09, S10, E03, E08, E09, E10 |
| STILL THERE | 5 | S01, S11, S12, S13, E12 |
| NOT TESTED | 9 | S02, S03, S05, S06, S07, E01, E05, E06, E11 |

## New problems

| id | match / clip / frame | type | sev | what's wrong | anim, dir (sprite) | crop |
|---|---|---|---|---|---|---|
| N01 | c01/003 f00-f10, c02/001, c02/005, c02/012, c05/009 | ENGINE | low-med | The score plate fades to about 30% whenever a player is under it. In c02/001 a Chelsea player is drawn fully opaque across "0-0", and in c01/003 the score stays faint for about 0.8 s. The plate is unreadable at exactly the moments the camera is near the top touchline. | – | `crops2/c01_c003_score_fade_f00_vs_f12.png`, `crops2/c02_c001_hud.png` |
| N02 | c05/008 still @1625,562 (f00-f02) | ENGINE | low | The free-kick wall is a tight single-file column about 20 px apart on screen. Four City players overlap into one "totem", with identical poses and stacked heads. Spread the wall across the ball-goal line, or offset each player sideways. | – | `crops2/c05_c008_1625_562.png` |
| N03 | all clips (clock) | ENGINE | low | There are now two clocks. The mm:ss countdown (1:02) sits above the match-minute tag (27'), and they disagree in meaning. ISS shows only the minute, so drop or shrink the countdown. | – | `sheets2/c01_c004_4x3.png` |
| N04 | c02/009 f00-f22 (replay) | ENGINE | low | The replay restarts inside the same 2 s burst: f20 jumps back to the build-up seen at f04. Either the replay loops with no break, or two replay angles are cut together with no transition. Add a short wipe or fade between replay passes. | – | `sheets2/c02_c009_4x3.png` |
| N05 | c01/002 @1113,611 | SPRITE | low | The redrawn feet-first slide still throws pale "debris" flecks around the slider. These are separate grey-white pixels floating on the grass, and no other animation has them. | slide, a060-a090 | `crops2/c01_c002_1113_611.png` |

## Summary

- **Fixed:** the redraw and engine fixes clearly landed for the Leeds pink-key leak, the floating referee, the keeper dive pop, the score backing plate, replays showing the score, and the keeper's positioning.
- **Improved:** the slide, per-club names, camera speed, off-ball movement and pressing, and the match-minute tag.
- **Still there:**
  - camera-facing faces (a150-a210) with the sunglasses eye band;
  - grey far-leg socks;
  - Arsenal reading maroon;
  - players washed out under the bottom HUD bar.
- **Not tested:** the headline engine items (celebration, early score update, small score card, referee kit switch) were never exercised in these clips.
  - The next capture should include a live goal (start the 2 s burst on the goal event) and a black-kit side against a black referee.
