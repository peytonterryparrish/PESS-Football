# Play test v1.0.3b review

**Input:** `Saved/playtest_v103b/` (7 matches with clips: 01, 02, 04, 05, 06, 07, 08) and `Saved/playtest_v103b_r3/01_arsenal_everton/` (the re-run of match 03, 15 clips, labelled `r3` below). That is 122 clips in all. Most clips have 24 frames at 80 ms each; a few are shorter (02/006 has 17, 05/011 has 14, 06/004 has 22, r3/006 has 14).

**Method:**
- Built a 4x3 sheet of every second frame for every clip (`sheets/<m>_c<clip>_4x3.png`) and a 6-frame sheet for every clip (`sheets/<m>_c<clip>_6.png`).
- Built a per-match overview of all stills (`sheets/<m>_overview.png`).
- Built per-match player mosaics: every player found on the pitch in every full-size still, cropped and shown at 2x (`sheets/<m>_players_N.png`, about 1,040 player crops in all).
- Took full-size 3-4x crops of anything suspicious (`crops/`).
- The logs only contain start-up lines (sprite-set loads). There are no match events in them, so all findings come from the images.

**Limits:**
- The GIFs are half size at 12.5 fps. That is too coarse to judge foot sliding, running in place, or a direction flickering for a single frame.
- I tried automated camera-compensated tracking, but it was unreliable because the striped grass breaks the phase correlation. I did not use its numbers.
- Those three checks still need a full-rate capture.

Coordinates are full-resolution (1920x1080) pixel positions from the still for that clip, unless a frame is given.

## Findings

| id | match / clip / frame | type | sev | what's wrong | anim, dir (sprite) | crop |
|---|---|---|---|---|---|---|
| S01 | 01/c002 still @1787,135; also 01/c004 @773,616, 01/c005 @943,493, 01/c009 @1497,394, 02/c004 @1121,827, 02/c007 @1031,236, 04/c010 @724,364, 07/c014 @1782,960 | SPRITE | med | **Looks like a different artist.** Players facing the camera have a bigger, rounder head. The eyes are one solid dark band that reads as sunglasses, and the body is chunkier than the side and back views. It shows across many clubs and in almost every match. | run/jog toward camera, a150-a210 | crops/01_c002_1787_135.png, crops/02_c007_1031_236.png |
| S02 | 01/c016 still @553,588 | SPRITE | med | Bulky red player: wider torso, a pale highlight streak at the waistband, and an arm crossing the chest. Proportions don't match the other red players in the same frame. | run, a090-a120 | crops/01_c016_553_588.png |
| S03 | 01/c003 still @664,210 | SPRITE | med | In the dejection (hands-on-head) pose the EWP shirt renders dark maroon, while the shorts and the other players' shirts are bright red. The shade ramp for this animation maps to the wrong part of the kit palette. | dejection, a150/a210 | crops/01_c003_664_210.png |
| S04 | 02/c011 still @998,543 and @825,759 | SPRITE | **high** | **Colour-key error.** The white Leeds kit shows salmon/pink patches on the shirt side, the hip and the thigh, so template red is leaking through. It happens on the same frames for two different players. | walk/jog, a060-a090 | crops/02_c011_998_543.png, crops/02_c011_825_759.png |
| S05 | 05/c001 still @1470,712 (and every Sunderland player in match 05) | SPRITE | low | The all-black kit renders as a flat silhouette with no fold or shade detail, so the body reads as a blob. | all anims, all dirs (black kit) | crops/05_c001_1470_712.png |
| S06 | 06/c013 still @1813,421 | SPRITE | med | This Norwich shirt is lemon yellow and the socks are orange. Every other Norwich player is golden yellow with yellow socks. The per-take shirt shade doesn't match the other takes. | walk, side-on ~a090 | crops/06_c013_1813_421.png |
| S07 | 07/c012 still @702,350 vs 07/c003 still @781,569 | SPRITE | med | **The Blackburn halves kit swaps sides.** Two near-identical camera-facing views put the blue half on opposite sides. Mirrored directions flip the halves mask. | idle/jog, a150 vs a210 (mirrored pair) | crops/07_c012_702_350.png, crops/07_c003_781_569.png |
| S08 | 01/c005 still @1483,240; 01/c001 still @322,766; same on refs in every match (02/c000 @676,311, 04/c006 @437,340, 06/c000 @291,752, 07/c000 @751,595...) | SPRITE | **high** | **The referee floats.** On every running frame his feet sit about 15-20 px above his shadow. It is very visible because he is often alone in shot. Some camera-facing player frames do the same (05/c001 claret player @985,500, about 13 px). | referee run (R01/R02), all 8 dirs; player jog a180 | crops/01_c005_1483_240.png, crops/01_c001_322_766.png, crops/05_c001_kit_clash_ref_black.png |
| S09 | r3/c013 still @346,486; 07/c007 still @1030,420 | SPRITE | **high** | **The feet-first slide looks like a different artist.** It has soft, resampled edges, no dark outline, a larger apparent scale, and pale fleck pixels around it. Every other sprite is crisp pixel art. | slide (feet-first), screen-right a090-a120 (r3), screen-left a270 (07) | crops/r3_c013_346_486_slide.png, crops/07_c007_slide_f00-03.png |
| S10 | 06/c013 still @1682,710; 06/c007 @1255,569; 06/c013 @1691,674 | SPRITE | low-med | West Ham walking toward camera: oversized head with a big black hair mass and dot eyes. More cartoony than the same kit in the side views. | walk, a150-a210 | crops/06_c013_1682_710.png |
| S11 | 08/c000 still @935,491; 06/c002 @966,475; 06/c003 @487,203; 08/c011 @1688,622 | SPRITE | low | White socks read grey on one leg because the shading on that leg is too dark. On Wigan and West Ham the two socks look like different colours. | run/walk, side dirs a060-a120 / a240-a300 | crops/08_c000_935_491.png |
| S12 | 01/c012 still @742,320; 01/c011 @947,563 | SPRITE | low | Camera-facing idle/stand: stiff pose and the same sunglasses band over the eyes (see S01). | idle, a180 | crops/01_c012_742_320.png, crops/01_c011_947_563.png |
| S13 | r3 (Arsenal) all clips, e.g. r3/c000 @1141,335 | SPRITE | med | The Arsenal shirt renders dark maroon/brown, close to West Ham's claret, instead of red. Check the kit colour mapping for this club. | all anims, all dirs | crops/r3_c000_1141_335_arsenal_shirt.png |
| E01 | 05 all clips, e.g. 05/c001 @985,500 | ENGINE | **high** | **Kit clash with the referee.** Sunderland wear all black and so does the referee (black with red trim). At normal zoom the referee can't be told from a Sunderland player. | – | crops/05_c001_kit_clash_ref_black.png |
| E02 | r3/c010, 05/c006, 01/c006 (camera on the far touchline) | ENGINE | med | The HUD score has no backing panel. When the camera shows the ad boards, "1-0" sits over the "TURBO" board and "0-0" over "PIX COLA", and both are hard to read. | – | crops/r3_c010_hud_under_boards.png, crops/05_c006_hud_under_boards.png |
| E03 | all matches (HUD names) | ENGINE | med | **Tiny shared name pool.** Both teams use the same surnames (T./O. Hartigan in 08, J./L. Illingworth in 05, N./G. Rowntree in 02). Petrov, Vidic, Pickering, Rowntree and Underhill appear for nearly every club. "Vidic" is a real player's name. | – | crops/hud_names_same_surname_08c001_05c005.png |
| E04 | 08/c013 f00→f01 | ENGINE | **high** | **The keeper pops out of a dive.** He goes from horizontal and airborne to upright holding the ball in one frame (80 ms), with no landing or get-up. His shadow also jumps. | (NK1 dive→catch transition) | crops/08_c013_keeper_f00-04.png |
| E05 | 01/c014 (82' goal), 01/c003, 07/c002, 04/c012, 04/c014 | ENGINE | **high** | **Celebrations are flat.** For the whole 2 s after a goal the scorer and his team-mates stand still near the six-yard box, and the conceding side is static too. There is no celebration run, knee slide or team-mates mobbing. Some clips do show arms-up and hands-on-head poses, but nobody moves. | – | sheets/01_c014_4x3.png |
| E06 | 01/c014 f00-f02; 04/c012, 04/c014 | ENGINE | low | The goal banner shows the old score ("2-2") for about 3 frames before flipping to "2-3". On "GOAL / Underhill 2 goals" the HUD still shows the old score (1-1). The score updates late. | – | sheets/01_c014_4x3.png, sheets/04_overview.png |
| E07 | 01/c002 f00 (goal replay build-up) | ENGINE | med | No keeper in or near the goal mouth while the attack comes in. Two defenders stand in the box and the goal is empty. Needs confirming from the live (non-replay) footage. | – | crops/01_c002_f00_goalmouth_no_keeper.png |
| E08 | 07/c007 f00-f04, 01/c004, 06/c000, 06/c002, 08/c004 | ENGINE | med | **Camera whip-pans.** It moves about 150-200 px per frame (about 2,000 px/s) to chase long balls, so the action you were watching vanishes in one frame. ISS leads the ball smoothly and keeps the receiver in view. | – | crops/07_c007_slide_f00-03.png, sheets/07_c007_6.png |
| E09 | 01/c000, 05/c007 (goal kicks), 01/c014, 02/c001, 04/c002, 04/c006, 06/c004, 06/c007, 08/c001 | ENGINE | **high** | **Dull, sparse play off the ball.** Many shots have only 3-8 players on screen and most of them are jogging or standing. At goal kicks and restarts the players stand like statues for the whole burst. There is little pressing or overlapping, and close-ups rarely show a crowded box. | – | sheets/01_c000_4x3.png, sheets/05_c007_4x3.png, sheets/02_overview.png |
| E10 | all matches | ENGINE | low-med | The clock counts down from about 3:00 per half (mm:ss), but the banners and half-time sheet use match minutes (19', 82'). ISS counts match minutes up. Play also runs on at 0:00 for 2 s or more (08/c013, 05/c005) with no added-time indicator. | – | sheets/08_c013_4x3.png |
| E11 | 01/c003, 01/c014, 07/c002 | ENGINE | low | The big goal-score numerals (about 200 px tall) sit over the goalmouth and penalty box during the restart and celebration, covering the players. | – | sheets/01_overview.png |
| E12 | 01/c015 @1205,960; 04/c009 @961,942; 05/c008 @999,943 | ENGINE | low | The bottom HUD bar and minimap cover the bottom ~9% of the pitch. Players and the ball are washed out under it, and the camera doesn't offset to compensate. The minimap is very faint, with tiny dots. | – | sheets/01_players_3.png |
| E13 | 01/c002, 02/c008, 02/c011, r3/c013 (replays) | ENGINE | low | During replays the HUD (score and clock) is hidden and only a blinking "REPLAY" shows. With no score or goal context, the replay doesn't feel like a payoff. | – | sheets/01_c002_4x3.png |

**Counts:** 13 SPRITE (3 high, 7 med or low-med, 3 low) and 13 ENGINE (4 high, 4 med, 5 low or low-med).

**Not seen (checked for):**
- No game ball drawn in the art as well as the real ball. An apparent second ball in 04/c011 turned out to be overlapping crops of the same ball.
- No template blue or green showing.
- No sprites drawn in the wrong order.
- No players off the pitch.
- No crowd or stand glitches.

## Top 10 ENGINE issues, ranked by how much they hurt match feel

1. **E05 Flat goal celebrations.** Scoring is the big payoff, and right now everyone freezes.
   - *Fix:* after a goal, run a 3-4 s scripted beat. The scorer sprints to the nearest corner flag or touchline in the arms-up or celebration animation, and 2-3 team-mates chase him and converge. The conceding keeper and defenders play the dejection animation. Cut to the kick-off only after that.
2. **E09 Static, sparse play off the ball and statue restarts.** This makes the match feel empty and slow.
   - *Fix:* give off-ball players continuous support and marking movement: drift into channels, track runners, have full-backs overlap. Keep 2-3 defenders closing the ball carrier. At goal kicks and throw-ins, players should jog to their restart shape instead of standing. Cap any one player's idle time at about 1 s while the ball is live.
3. **E04 Keeper dive to upright in one frame.** The most visible animation break in goalmouth action.
   - *Fix:* add a land → lie → get-up chain after every dive (the round-3 get-up animation already exists). Hold the "caught, lying" pose for at least 300 ms. Only allow the upright catch state once the get-up finishes, and keep the shadow on the ground track the whole time.
4. **E08 Camera whip-pans on long balls.**
   - *Fix:* limit the camera's speed and acceleration (for example a max of about 900 px/s with ease-in and ease-out). Aim it at a point between the ball and where the ball will land, so the receiver is already in frame before the ball arrives.
5. **E01 Referee kit clash (Sunderland in black against a black referee).**
   - *Fix:* add the referee to kit-clash resolution. If either team's shirt is too close to the referee's (dark kits), switch the referee to his alternate kit (yellow, green or red), or pick the team's other kit.
6. **E07 Empty goal while the opposition attacks (seen in a replay).**
   - *Fix:* check the keeper's positioning state when play is near the box. Clamp him to a point on the line between the ball and the goal centre, inside the six-yard box, unless he is deliberately rushing out. Log the keeper's state when a goal is conceded so cases like this can be found.
7. **E10 Countdown clock in mm:ss against minute banners, and play running on at 0:00.**
   - *Fix:* show a counting-up match minute (0'-90') like ISS, scaled from real time. When play continues past the end of the half, show "+1" or flash the clock.
8. **E02 Score HUD unreadable over the ad boards.**
   - *Fix:* put a dark translucent rounded panel behind the score and crests, the same way the bottom name bar already has one.
9. **E03 Same surnames on both teams and across every club (and a real player's name).**
   - *Fix:* give each club its own seeded name list. Reject a surname that is already used in the match. Remove real players' surnames (Vidic).
10. **E06 / E11 Goal banners with the old score, and big numerals over the goalmouth.**
    - *Fix:* update the score before the banner appears. Move the big score card to the upper third of the screen, or shrink and fade it after 1 s, so the celebration (issue 1) can be seen.

## Top sprite offenders (anim, dir)

1. Feet-first slide, a090-a120 and a270 (S09). Soft edges, no outline, a different scale. Looks like another artist.
2. Referee run, all 8 directions (S08). Floats 15-20 px above his shadow on every frame.
3. Camera-facing run, jog and idle, a150-a210 (S01, S12, S10). Big rounded head, sunglasses eyes, chunkier body. Across all clubs.
4. Walk/jog, a060-a090, white kit (S04). Pink leaking through the colour key on the Leeds kit.
5. Camera-facing mirrored pair, a150/a210 (S07). The halves kit swaps sides.
6. Per-take shirt shade differences: dejection shirt maroon (S03), Norwich lemon take (S06), Arsenal shirt too dark (S13).
