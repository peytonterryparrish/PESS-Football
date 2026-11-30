# Play-test review B — v0.10.5 (runs 04, 05, 06, 07, 08)

Material: all stills as 2x2 sheets (`review_b/stills_<run>_<n>.png`), every clip as a 6-frame sheet (`review_b/g<run>_<clip>.png`), per-frame camera-pan estimate for every clip (phase correlation, half-res px), zoomed crops (`review_b/z*.png`, `review_b/c*.png`), logs.

Matches: 04 = WDC (claret) v FWR (white), AI v AI, one match, 3-1. 05 = pad home: WEC (yellow/green) v BFU (blue/white halves) 1-2 → SWB (navy) v DWS (red/white hoops, sunset, ref yellow) 3-0 → PBF (red/black) v BHS (white) started. 06 = NCC (black/white stripes) v BFN (blue/white), AI v AI, ref yellow, 2-1 (winner 90+4).

Issues already in REVIEW_A (pad re-collect, 12 m/s through-ball burst, referee in the lane / near ball, stadium material missing, counters not reset, AI v AI logging nothing) were seen again and are **not** repeated below. 04 and 06 again have no PFSPEED/PFPLAY/PFPASSLOST lines (A9).

## Log readings (run 05, pad = home)

| match | minute | home (pad) mean / sprint / top | away (AI) mean / sprint / top |
|---|---|---|---|
| m1 WEC v BFU | 85.8' | 5.24 / 21% / 10.4 | 5.75 / 20% / 10.2 |
| m2 SWB v DWS (cumulative) | 90.0' | 5.26 / 23% / 10.4 | 5.55 / 18% / 10.9 |

- AI top speed in this run is 10.2–10.9 m/s (not 12.0 as in run 01), but the AI mean is still 6–10% higher at equal or lower sprint share — same pattern as A1, no new finding.
- 81 PASSLOSTs; 47 are the A2 "≤2.9 m, no receiver, won by #9/#10" signature. Known.
- New small item: m1 "keeper crowded ticks" jumps 0 → 74 between 43.5' and 55.0' (one long episode of attackers crowding a keeper), and one loss `len 15.7 travelled 0.1 t 0.01 won by 11 (keeper)` at 23:30:02 — the keeper took the ball 10 cm off the passer's boot (see B9).

## Findings

| id | where (run/clip/frame, x,y full-res unless noted) | cat | sev | what's wrong | suggested fix | crop |
|---|---|---|---|---|---|---|
| B1 | 06 (ref "yellow"): still_001 (1330,570), 009 (1080,320), 010 (740,680), 013 (850,720); 05 m2 still_023 (1800,350) | SPRITE | **Med** | The recoloured yellow referee kit is mustard with a **dark maroon streak down the shirt front, maroon collar/cuffs, and yellow/white pixel leaks on the black shorts hem**. It reads as a dirty/blotched shirt, and the ref sprite is visibly softer (8-dir 128-frame R-set) than the crisp 12-dir players beside him. | Re-palette the R01/R02 yellow variant: map the original black-kit shade ramp to a clean yellow ramp (no maroon mid-tones), clear stray yellow pixels from the shorts mask. Longer term, redraw the ref at player resolution/12 directions. | review_b/z06_ref_kit.png |
| B2 | 04 (default black ref): still_005 ref (730,520) v FWR keeper still_005 (1590,500), still_004 (1420,250), still_002 (980,490) | KIT | Med | Black referee v **navy** FWR goalkeeper (navy shirt, shorts, socks). At play zoom both are "the dark one" (see 04 stills 002/004/005 sheets). Same class as A8 but a new case: the ref-v-keeper check must also catch black v navy, not just yellow v orange. | Include both keepers in the ref-kit clash test with a lightness+hue distance; if a keeper is navy/black/dark, switch ref to yellow/green. | review_b/z04_ref_keepers.png |
| B3 | 05/still_034 (0–640, 0–140); 08/still_012 + clip_012 f0 (0–360, 0–120) | HUD | **Med** | The score plate is so transparent that what is behind it reads through: in 05/034 the "SUPER BOOTS" board puts "JPER" between the 1-0 digits; in 08/012 **a BHS player runs through the middle of the plate and his body replaces the "-" of 0-0**, and the centre-circle line shows through in later frames. | Raise the plate's background opacity (≥ 85%) or add a solid inner panel behind the digits. Optionally fade the plate when the ball/players are under it. | review_b/c05_034_scoreplate_board.png, review_b/c08_012_sprite_over_plate.png, review_b/c08_012_plate_frames.png |
| B4 | 06/clip_011 f0–f20 (half-res 185,245 = full 560,740); 04/clip_016 (half-res 285,485 / 895,430) | STADIUM | Low | The coach/official figures (navy suit) stand **on the touchline itself**, feet on the line, during live play (throw-in in 06/011, full time in 04/016). They read as a 23rd person on the pitch. | Keep coaches in a technical area ≥ 2 m outside the touchline (and behind the AR's running lane). | review_b/z06_011_linesmen.png |
| B5 | 05/still_000 (35,860), 05/still_007 (975,515) | SPRITE | Low | The ball-boy's ball is drawn ~2x the size of the match ball (as big as his head), and he is desaturated grey (looks ghostly next to the crowd colours). | Use the match-ball sprite scale for the ball-boy's ball; give ball-boys a coloured bib/tracksuit. | review_b/c05_000_runoff.png, review_b/z05_007_ht.png |
| B6 | 05 m1 goal 06:18 still_000 / clip_000 f0 (HUD) | HUD | Low | During the goal show the name bar shows "P. HORSFALL" (nearest/controlled man) while the caption says HAWORTH scored; then switches to "H. GREENHALGH". The name bar is noise during goal shows. | Hide the name bar during goal shows / replays, or set it to the scorer. | review_b/g05_000.png |
| B7 | 06/still_013 (880–1080, 440–600); 06/still_002 (900–1060, 420–560) | ENGINE | Low | AI v AI confirms A5 in both teams: two BFN team-mates stacked one behind the other on the same line to the ball (013) and three NCC team-mates within ~1 m round the ball (002). Listed only as evidence that A5 also applies to the non-pad AI. | (A5 fix) | review_b/z_groups2.png |
| B8 | 04/clip_007 f0–f20 (GOAL 45+3', TURTON) | ENGINE | Low | Again no scorer run/team-mate mob: claret players stay spread out and FWR players stand still in the box while GOAL and the 2-1 card play. (05/000 does show a two-man jump celebration, so it works sometimes.) | Same as A3 — check why the celebration does not trigger in AI-v-AI/watch mode. | review_b/g04_007.png, review_b/c05_000_goalshow_pair.png |
| B9 | log 05 23:30:02 (`len 15.7 travelled 0.1 t 0.01 won by 11 (keeper)`); log 05 PFPLAY 43.5'→55.0' keeper crowded ticks 0→74 | ENGINE | Low | A pass was "won" by the keeper 0.1 m / 0.01 s after the kick — i.e. the passer kicked it straight into a keeper standing on him; and one long crowding episode around a keeper in m1 2nd half. | Don't allow a pass/clear whose first 1 m is blocked by the keeper; when the keeper has the ball, push attackers out to ~4 m. | — (log) |
| B10 | camera: all 68 clips of 04/05/06 | CAMERA | Info | Per-frame pans are ≤ 45 half-res px (the cap) except 05/014 f13 (54), 05/032 f18 (51) — slight over-cap, not visible as a jump — and the replay→kick-off cuts 04/013 f18 (377) and 05/030 f16 (306), which fade through dark as designed. No camera jumps found. | — | — |

### Checked and fine (04–06)
- Clock: single count-up clock, "45:00 +3", "90:00 +1/+2/+4/+5" all correct; frozen during goal shows, hidden in replays.
- Kits: white socks are white (FWR, BFN, WDC, BHS); no outfield clashes in any of the 5 matches; navy SWB reads fine even under the sunset grade (z_groups3). Keepers distinct from outfield kits (WEC dark/red, SWB green, DWS magenta).
- Sprites: no blotches/missing pixels/baked balls in ~40 zoomed player figures (z_groups1–4); feet on shadows; keeper catch (05/003, "SAVE!"), keeper dive (05/030, 05/032 replays) plausible.
- Half-time panels show non-zero fouls/yellow in 05 m2 (fouls 0 v 1, yellow 0 v 1) — fouls now happen.
- Banners "THROW IN", "HALF TIME", club name at FT fly in letter by letter (the gaps like "WHARFEN  D  A  L" in mid-frames are the animation, final frames are complete: c04_016_ft_banner.png).
- No corner kicks or free-kick walls appear in any sampled burst of 04–06, so walls/corner poses could not be checked here.

## Run 07 (pad = home): HBB (Barnet slot, all black) v WMB (Chelsea slot, royal blue) 1-0 → BFU (blue/white) v PBF (red/black, sunset) 5-3 → WEC v PWT kick-off

PFSPEED m1 at 90': pad 4.93 m/s mean, 21% sprint, **top 9.0** v AI 5.33, 13% sprint, **top 11.1**. The pad side never got past 9.0 m/s in 90 minutes while sprinting 21–23% of the time; the AI hit 11.1 while sprinting 13%. Same pattern as A1, but the top-speed gap is the widest yet (2.1 m/s). 103 PASSLOSTs (A2 pattern).

| id | where | cat | sev | what's wrong | suggested fix | crop |
|---|---|---|---|---|---|---|
| B11 | 07 m1, every still 000–013 (e.g. 000 (1150,500), 005 (1380,220)); 07/clip_008, 07/clip_012 | KIT | **High** | **HBB (pad side) plays in solid black shirt, shorts and socks, with no trim or shading lift, against WMB royal blue.** At play zoom, and especially in the half-size GIFs, both teams are dark silhouettes and can't be told apart (g07_008: every figure is a black blob). Barnet's real colours are amber/black, so an amber home or away kit exists to pick from. The v0.10.4 "dark kits lifted" fix has not reached this kit. | Kit-clash test on luminance as well as hue (black v navy/royal = clash), then switch to the amber kit. Apply the dark-kit lift (shirt highlight ramp, coloured trim) to pure-black kits. | review_b/z07_kits.png, review_b/g07_008.png |
| B12 | 07 m1: WMB keeper still_003 (1080,500), still_005 (1220,290), clip_012 f8–f17 | KIT | **High** | The WMB goalkeeper wears a **black shirt/shorts/socks with olive sleeves**, almost identical to the **all-black HBB outfield** he plays against. In the goal-kick sequence (c07_012) the keeper and the HBB forwards next to him are indistinguishable. | Run the keeper kit against the *opponent's* outfield kit as well as his own team's; pick a contrasting keeper kit (yellow/green/grey). | review_b/z07_keeper_vs_black.png, review_b/c07_012_goalkick.png |
| B13 | 07 m2 clip_019 f16–f23 (29:13–29:20; keeper at half-res 330,270 → 505,550), followed by 3-0 in still_020 (keeper on the floor at 735,275, ball in the net) | KEEPER | **Med** | The PBF keeper stands **outside his penalty area, ~20 m from an empty goal**, in a set crouch, facing a dribbler who is still at the D. He is beaten, and the next still is 3-0 with the keeper lying on the ground and the ball in the far corner. m2 ended 5-3 (8 goals). Also, his kit (red shirt, black sleeves and shorts) is nearly his own outfield kit. | Clamp the keeper's "come out" position to his own box unless he is going for a loose ball he can win first. While a dribbler is > 18 m out, hold the line at 4–6 m off goal on the ball–goal-centre line. Give the keeper a distinct kit. | review_b/c07_019_empty_goal.png, review_b/c07_019_keeper_zoom.png |
| B14 | 07/clip_012 f6 (GOAL KICK banner), and all fly-in banners | HUD | Low | The goal-kick banner flies in letter by letter, and for ~2 frames it reads **"GOAL"** alone in the same orange font as the real goal caption (c07_012 f6). For a moment a viewer reads "GOAL". | Animate set-piece banners as a whole word (slide/fade), or start "GOAL KICK" from the right-hand word. | review_b/c07_012_goalkick.png |
| B15 | camera 07/clip_008 f18 (63 px), clip_013 f19 (60), clip_007 f3 (55), clip_028 f8 (50) | CAMERA | Low | Pans at 50–63 half-res px per frame (≈ 20–25 m/s), above the 45 px cap seen in every other run, on counter-attacks. Not a cut, but a visible lurch. (clip_030 f13 = 251 px is the replay→kick-off cut, fine.) | Clamp camera speed after the lead/look-ahead offset is added, not before. | review_b/g07_008.png |

## Run 08 (AI v AI): BFM (sky blue) v BHS (white), 0-0

Only 13 bursts (17 in run 04). The last one is at 87:18, so full time was not captured. No PFSPEED/PFPLAY lines (A9). Kits, black referee, white socks and keepers all read clearly, and the camera stays within the cap. Findings: B3 (player showing through the score plate), and one low item:

| id | where | cat | sev | what's wrong | suggested fix | crop |
|---|---|---|---|---|---|---|
| B16 | 08/still_006 half-time panel (shots 1 v 3); 08 0-0 at 87'; 06 HT also low | ENGINE | Low | AI v AI produces very few shots: 4 shots in 45 minutes in 08, finishing 0-0. In run 07 m2, with the pad, there were 8 goals. Chance creation between two AI sides is thin. With A2, this points at the AI recycling possession instead of shooting. | Check AI shot thresholds (distance/angle/pressure) and give the final-third carrier a shoot-or-cross option before the blind-kick fallback. | review_b/stills_08_01.png |

## Top 5 (new in this review)

1. **B11 + B12 — black-on-dark kit clashes (High).** In run 07, Barnet-slot HBB plays in all-black against royal-blue WMB, and WMB's keeper is also black. In the GIFs the two teams and the keeper are indistinguishable silhouettes. The clash test needs a luminance check (black v navy/royal, keeper v opponent outfield), and the pure-black kit never got the v0.10.4 dark-kit lift. (z07_kits.png, z07_keeper_vs_black.png, g07_008.png, c07_012_goalkick.png)
2. **B13 — keeper wanders outside his box (Med).** In 07 m2 (29:13–29:20), the PBF keeper stands ~20 m out in front of a dribbler at the D, with the goal empty. 3-0 follows, and that match ends 5-3. Clamp the keeper to his box unless he can win a loose ball. (c07_019_empty_goal.png)
3. **B1 + B2 — referee kit (Med).** The yellow ref kit has a maroon streak, cuffs and collar plus pixel leaks on the shorts, and the R-set ref is softer than the players. The black ref v the navy keeper (run 04) is a new kit clash the A8 check would miss. (z06_ref_kit.png, z04_ref_keepers.png)
4. **B3 — see-through score plate (Med).** A player's body replaces the "-" in 0-0 (08/012), and an ad board shows through between the digits (05/034). Make the plate opaque. (c08_012_sprite_over_plate.png, c05_034_scoreplate_board.png)
5. **B14 + B15 — presentation polish (Low).** The "GOAL KICK" fly-in reads "GOAL" for two frames. Run 07's camera pans exceed the cap at 50–63 px/frame. Coaches stand on the touchline (B4), and the ball-boy's ball is drawn at 2x size (B5).

Not seen in any burst of runs 04–08: corner kicks, free-kick walls. These still need a targeted capture.

