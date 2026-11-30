# Play-test review A — v0.10.5 (runs 01, 02, 03)

Material reviewed: all 85 stills (as 2x2 contact sheets `review_a/stills_<run>_<n>.png`), GIF frame sheets for the event clips (`review_a/g<run>_<clip>.png`), auto-extracted sprite sheets of every on-pitch figure in every still (`review_a/sprites_<run>_p*.png`, zooms `review_a/zoom_spr_*.png`), zoomed crops (`review_a/c*.png`), and the three logs. Run 03 finished generating (35/35 clips) before review.

Matches covered: 01 = PWT v KDN (Bury v Arsenal slot, pad = home) → RWB v ACC → BFN v GLB (kick-off only); 02 = WMB v EWP (AI v AI); 03 = WMF v IWA (Sunderland v Man Utd slot, pad = home) → OMF v GWT.

## Speed numbers (PFSPEED, from logs)

| run / match | minute | home mean | home sprint | home top | away mean | away sprint | away top | away/home mean | away−home top |
|---|---|---|---|---|---|---|---|---|---|
| 01 m1 PWT(pad) v KDN | 89.4' | 5.25 m/s | 25% | 10.4 | 5.85 m/s | 16% | **12.0** | **+11%** | +1.6 m/s |
| 01 m2 RWB(pad) v ACC (cumulative*) | 84.2' | 5.41 | 25% | 10.4 | 5.69 | 16% | 12.0 | +5% | +1.6 |
| 03 m1 WMF(pad) v IWA | 90.0' | 5.69 | 24% | 10.2 | 5.86 | 18% | 11.7 | +3% | +1.5 |
| 03 m2 OMF(pad) v GWT (cumulative*) | 82.8' | 5.53 | 23% | 10.2 | 5.58 | 19% | 11.7 | +1% | +1.5 |
| 02 AI v AI | — | no PFSPEED/PFPLAY/PFPASSLOST lines logged | | | | | | | |

\* PFSPEED/PFPLAY are not reset when the run rolls into the next match: in run 01 the second match's first line (0.6') already shows away top 12.0 and home 24% sprint carried over, so match-2 numbers are blended with match 1.

Readings:
- The mean-speed gap is smaller than before (1–11%), but in run 01 m1 the AI side is still **11% faster on average while sprinting 9 points less often** (16% v 25%). So the AI's base jog/run speed is higher than the human side's, not just its sprint share.
- **Top speed: the AI reaches 11.7–12.0 m/s (42–43 km/h) in every match; the human side tops out at 10.2–10.4 m/s.** 12 m/s is Usain Bolt pace. Elite footballers top out around 9.5–10.3 m/s. The pace spread is still wide at the top end, and that is where "they out-run me" is felt: in chases for through balls.
- The home sprint share is pinned at 23–25% in every line, which looks like the scripted pad holding sprint all the time. The means (5.3–5.9 m/s ≈ 20 km/h) only make sense as "while moving" figures.

## Pass-loss pattern (PFPASSLOST)

47 of 72 losses in run 01 (26 of 64 in run 03) have the same signature: `travelled ~2.4 m, t 0.34 s, to -1 (no receiver), won by 9 or 10`. They come in strings 0.7 s apart, e.g. run 01 22:11:18.1 → 22:11:21.7: six in a row, all won by #9; 22:02:26–22:02:29: five, all won by #10; run 03 22:46:45–22:46:47: four, all by #10. The ball is kicked with no target straight into the same pressing forward 2.4 m away. Possession comes back and the same thing happens again within 0.7 s: a pinball loop. This is probably also why pass completion is only 36–50%.

## Findings

| id | where (run/clip/frame, x,y full-res unless noted) | cat | sev | what's wrong | suggested fix | crop |
|---|---|---|---|---|---|---|
| A1 | logs 01, 03: every PFSPEED line | ENGINE | **High** | AI top speed 11.7–12.0 m/s v human 10.2–10.4. AI mean is +11% in 01 m1 while it sprints less (16% v 25%), so its base run speed is higher. The "other team is faster" complaint is reduced but not gone. | Clamp the absolute top speed for both sides at about 9.5–10 m/s, and scale the AI's non-sprint run speed to the same curve as the human side. Then compare the means at equal sprint share. | — (log) |
| A2 | logs 01 (22:02:26–29, 22:11:18–22, 22:12:16–19, 22:13:29–31), 03 (22:41:07–10, 22:46:45–47) | ENGINE | **High** | Repeated no-target kicks blocked after 2.4 m by the same opponent (#9/#10), every 0.7 s, 4–6 times in a row: a pinball loop. It is 65% of all pass losses in run 01. | When a carrier is pressed with no receiver, don't fire a blind kick into the presser. Shield, turn or dribble instead, or aim it away from opponents within 3 m. Add a cooldown after a blocked kick, and give the blocker clean control instead of a loose deflection. | — (log) |
| A3 | 01/clip_028 f0–f12 (goal show 2-1, 55:18), left goal at half-res (55–350, 90–300) | ENGINE | Med | During the GOAL show two white (ACC) outfielders stand inside the net / behind the goal line next to the post, and the keeper stands outside the box. The scorer (Horsfall, ringed) walks alone near the penalty spot: there is no celebration run and no team-mate mob (v0.10.3 feature not seen). | After a goal, move defenders out of the goal frame (clamp to the field of play) and trigger the scorer's run plus team-mates converging. Check that the celebration state actually starts in watch/pad mode. | review_a/c01_028_goalshow.png, review_a/g01_028.png |
| A4 | 03/still_004 (1340,560); 02/still_005 (850,370); 01 m1 several stills | ENGINE | Med | Referee (black kit) stands within 1–2 m of the ball, in the passing lane between kicker and team-mates, and runs with the pack in 02/005. It reads as an extra player and blocks the view. | Keep the referee 10–20 m from the ball on the diagonal, off the ball-to-goal line. Push him away when the ball approaches. | review_a/c03_004_ref_ball.png, review_a/c02_005_clump.png |
| A5 | 02/still_005 (900,520) | ENGINE | Med | Two red (EWP) team-mates overlap, arm through body, both chasing the same loose ball next to a blue player. Team-mates converge rather than one pressing and one covering. Similar 3-man stacks: 01/clip_001 f23 (half-res 1450-960=490,790-540=250), 03/clip_034 f16/f23. | Add separation steering between team-mates (min ~1.5 m) and allow only one chaser per side; others hold their support positions. | review_a/c02_005_clump.png, review_a/g01_001.png |
| A6 | 01/clip_014 f8–f23, 01/clip_016, 01/clip_017 (REPLAY) | HUD | Low | During a goal replay the score plate already shows the post-goal score (3-2, 4-2, 4-3) while the goal is being replayed. The clock is hidden but the minimap and the name bar stay on top of the crowd. | Show the pre-goal score during the replay, or hide the score plate along with the clock. Hide the minimap during replays. | review_a/g01_014.png, review_a/g01_016.png |
| A7 | 03/still_034, clip_034 f0–f8 (free kick, 90:00+4) | HUD | Low | The free-kick hint "STICK AIM / Y/X HEIGHT / HOLD B POWER / TAP A SHORT" is in a tiny font and unreadable at 1080p. The "FOUL!" banner sits right on top of the kicker's power meter (power bar drawn under the banner). | Use the HUD font at ≥ 18 px for the hint. Offset the power meter off the banner band, or fade the FOUL banner before aiming starts. | review_a/c03_021_ref_vs_gk_and_034_fk.png, review_a/g03_034.png |
| A8 | 03 m2 (OMF v GWT), stills 021/022/024/026/029: ref (190,360 in 021) v GWT keeper (1000,510 in 021) | SPRITE | Low | Referee switched to yellow (log "referee change kit: yellow"), but the GWT keeper wears orange. At play zoom both read as "the orange one", e.g. 03/still_024 (980,500) and (620,760). The keeper's orange vest with dark purple sleeves looks like a bib over a black shirt. | Add a hue-distance check between the ref kit and both keepers (not just outfield kits). Pick black/green/cyan when a keeper is orange/yellow. | review_a/c03_021_ref_vs_gk_and_034_fk.png |
| A9 | logs 01, 03 (match 2 and 3 lines) | ENGINE (instrumentation) | Low | PFSPEED/PFPLAY counters are not reset between back-to-back matches (top 12.0 and sprint % carry into the next match at 0.6'), so later matches can't be judged. Run 02 (AI v AI) logs no PFSPEED/PFPLAY/PFPASSLOST at all, so AI-v-AI pace can't be compared. | Reset the stats at kick-off of each match. Emit PFSPEED in watch mode too. | — |
| A10 | logs: every stadium load ("PF stadium bury Daylight: material missing", leyton-orient/everton Floodlit_Night, chelsea/sunderland/ipswich-town Daylight, darlington Sunset) | ENGINE | Low | The lighting/time-of-day material is missing for every stadium. Rendering falls back. Night matches (01 m2) look like a darker day with no floodlight pools. | Ship or fix the path of the per-lighting stadium materials. | — |
| A11 | 03/still_008 (half-time panel) v log 03 PFPLAY 42.9' | HUD | Low | The half-time panel says shots 5 – 5 and fouls 0 – 0. The log at 42.9' says "shots 2" (it may count the pad side only). Zero fouls in 45 min is unrealistic, though a FOUL does happen in 03/034. | Check the two shot counters agree. Look at the foul rate (maybe too lenient on sliding tackles: several slides are visible in 01/003, 03/009, 03/014 with no fouls). | review_a/stills_03_008.png |
| A12 | 01/clip_018 (21 frames), 01/clip_034 (13 frames) | (recording) | Info | These clips are truncated (24 expected). 018 ends with a hard cut into the next match (camera shift 245 px at the last frame), which is expected at full time. | None (recording artefact). | — |

### Checked and fine
- One clock: it counts up, shows "45:00 +3/+4" and "90:00 +2/+3/+4" correctly in all three runs, and hides during replays and fades. The goal caption's minute uses football convention (55:18 → "56'"), which is correct.
- Kits: KDN (Arsenal slot) reads wine red, not brown. PWT white socks are white, not grey (c01_000_mid.png). No outfield kit clashes in any of the 6 matches (PWT white v KDN wine; RWB red v ACC white; WMB blue v EWP red; WMF red/white stripes v IWA blue; OMF blue v GWT black).
- Sprite style: no blotches, baked-in balls, missing pixels or off-style takes found in the sprite sheets (~690 figure crops). Keeper throw (02/000), keeper hold (01/006), keeper dive/land (01/014), header (03/003), slides (01/003, 03/009, 03/014) and the celebration arms-up (01/016) all use plausible poses with feet on their shadows.
- Camera: no unexplained jumps. Per-frame pans are ≤ 45 half-res px (about 16 m/s, ball-following) except the full-time cut in 01/clip_018.
- Goal show (GOAL + scorer line, then the "2 – 1 / 56' HORSFALL" card), the half-time panel, the full-time banner, and the crowd/flags/cameramen render without glitches.

## Top 5 worth fixing
1. **A1 – AI top speed still 11.7–12.0 m/s v human 10.2–10.4**, and the AI's mean is still up to 11% higher while it sprints less. Cap absolute top speed (~10 m/s) and use one run-speed curve for both sides.
2. **A2 – Blind-kick pinball loop:** no-target kicks blocked at 2.4 m by the same presser, every 0.7 s, 4–6 times running. It is 65% of pass losses in run 01 and keeps pass completion at 36–50%.
3. **A3 – Goal show:** defenders standing inside the net or behind the goal line, and the scorer celebrating alone with no run or mob.
4. **A4/A5 – Crowding:** the referee stands in the passing lane within 1–2 m of the ball, and team-mates overlap while both chase the same ball.
5. **A9 + A6 – Measurement and HUD:** reset PFSPEED per match and log it in AI v AI, so pace fixes can be verified. During replays show the pre-goal score (or hide the plate) and hide the minimap.
