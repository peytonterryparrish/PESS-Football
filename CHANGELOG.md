# Changelog

## v0.35.0: seven game modes

GAME MODES in the main menu: Arcade, Be a Pro, Manager, Score Match, Top Goal, Tactician and Super Strikers, with the ordinary friendly as the eighth card.
- **Code:** the match's side is `PFMode35.cpp` (`FPFMatchSetup::Mode35`; 0 is an ordinary match). The screens are `PFModes.cpp`, `PFModePlay.cpp`, `PFModePro.cpp` and `PFModeMgr.cpp`.
- **Saves:** `pf_modes.txt` and `pf_manager.txt`.
- **Tests:** `-pfmodetest=<1..7>` plays a mode by itself, `-pfmodetest=stat<mode> -pfmoden=<matches>` measures whole matches without drawing, `-pfmodetest=save` checks the saves.

## v0.15.0: the International Cup, the Card Store, a kit picker, a real stadium, and players who grow old

**International Cup.** It replaces PLAY MATCH in My Nation. It is a whole offline tournament for your own sticker eleven: eight groups of four, the last sixteen, quarter-finals, semi-finals and a final, with penalties in the knockouts. Your side takes the place of the nation whose kit you wear.
- **Prize money:** a win pays 1,500 francs, plus more against strong sides. A draw pays 700, a defeat 250 and every goal 150.
- **Round bonuses:** reaching the last sixteen pays 3,000, the quarter-finals 6,000, the semi-finals 12,000 and the final 20,000. Winning the cup pays 50,000.
- **Save:** it has its own save (`pf_intcup.txt`), so the COUPE from the main menu carries on as before.

**Players grow old.**
- **First pack:** a man is 18 the first time you pack him.
- **Ageing:** he gets a year older for every 10 matches he plays for you.
- **Retirement:** at 34 his sticker says LAST YEAR, and at 35 he retires and leaves your album.
- **Where it shows:** his age and position are on every sticker you own, and in the player panel.

**1,000,000 francs for testing.** They are given once, the first time this version loads your album. The save from before is kept beside it as `pf_mynation.txt.before_v015`.

**Card Store.** OPEN PACKS is now the CARD STORE, a side-scrolling pixel shop.
- **Your man:** your own player, in your kit, walks along the shelves. A buys the pack in front of him.
- **National packs:** the wall of 32 national packs sells five men of one nation.
- **The counter:** the shopkeeper asks what he can help you with, sells any pack from a list and buys your doubles.
- **Five packs:** ROOKIE 250, CLASSIC 500, GOLD 1,500 (one Silver or better), PRESTIGE 4,000 (one Gold or better) and ICON 12,000 (one Ruby or better).
- **National packs:** 2,000 francs, with one Silver or better.

**Name & Kit.** The kit picker is the match player's own kit, cut out with no skin or hair: shirt, shorts and socks, front and back, blown up with hard pixels. The kits on either side are the next nations'. An edited kit shows as edited.

**Team screen.**
- **Layout:** the player panel and the SWAP IN rack share one narrow column on the left, and the whole pitch is in view, right back included.
- **Stadium:** it is a new painted 1998-style bowl, rendered in 3D and painted as pixel art. Its seats, crowd shirts, banners and big screen take your kit's colours, and the main stand flies your nation's flag.
- **Pitch:** the pitch has bright mowing stripes.

**The match.**
- **Kits:** every nation's kit is recoloured part by part (shirt, trim, shorts, socks, numbers). Hair, skin and boots are never touched, so the USA's grey hair and the white bleeding through their shorts are gone, and the same goes for every other nation.
- **Cameras:** CAMERA is in the pause menu (left and right change it), and kick-off shows which camera is on and that Tab / View changes it. A new SUPER CLOSE-UP camera is the closest yet.
- **Keepers:** a keeper now plays from a set chosen by the goal he defends. Once you approve keeper takes drawn from behind, the keeper of the goal at the bottom of the screen will use them. Until then both keepers use the front-on takes.
- **HUD:** the faces in the bottom corners show the whole head.

**Stickers and flags.** All 704 portraits are on one pixel grid, Belgium's, with every face centred at the same height. The waving flags are pixelated: whole-pixel columns that rise and fall a pixel at a time.

**Tested:**
- The animation test passed with 0 failed on 96 sets.
- **Packs:** 20,000 of each of the six packs met their promise every time, the national packs held only that nation's men, and the save came back identical.
- **Cups:** 400 whole cups had no faults.
- **Other tests:** the ball test and the team-screen test (pad and mouse) passed.
- **Captures:** a USA v Germany match was watched on the broadcast and super close-up cameras.

## v0.14.2: the keepers walk and run

Keepers no longer glide in their standing pose. The owner picked one keeper walk and one keeper run from 24 new takes on the approval board, and both play in the match in all eight directions, in every nation's keeper kit.
- **Walk:** when he walks back to his line, steps across his goal or comes out slowly.
- **Run:** when he comes off his line at pace.
- **Directions:** drawn facing east, north-east, north, south and south-east; the other three are mirror images.

**Tested:** the animation test passed with 0 failed on all 96 sets. In a watched match the keepers drew the new walk for 12,079 frames and the run for 2,677, and the screenshots show the recoloured kit in stride. Only the keeper animation files changed, so this build is v0.14.1's with the new keeper atlas, and its menus still show V0.14.1.

## v0.14.1: the owner's 137 approved animations in the match

The figures move. All 137 takes the owner marked Best on the billboard are in the match, and nothing else:
- **Each player:** walk, jog, run, sprint, dribble, stand, the ready stance, shots, passes, crosses, volleys, headers, chest control, first touches, slide and standing tackles, throw-ins and celebrations.
- **The keeper:** his set position, high catches, punches, tips over the bar, parries, and short, low, medium, high, long and dramatic dives to both sides, with his get-up.

How they play:
- **Directions:** every outfield take plays in all eight directions. Kicks and tackles are drawn for each direction, so he always strikes with his right foot.
- **Contact:** the ball leaves on the drawing where the boot, head or hands strike.
- **Dives:** they go to the side the ball is on, and the landing is found from the drawings.
- **The owner's picks:** the relaxed walk replaces the old walk, and the relaxed jog is the jog for two players in three. A hard shot is struck with the lean-and-hop takes.
- **Variety:** where an action has several takes, each man has his own.

**Every nation's kit.** The takes are drawn in the France kit and recoloured to each nation's home kit, change kit and keeper kit when the match loads (about a second per side). An edited kit recolours them too. Striped and checked shirts show their main colour.

**Tested:** the new animation test (`-pfanimtest`) passed with 0 failed. It loads every nation's home, change and keeper sets (96 sets) and resolves every take's frames in each direction it is drawn in: 9,856 takes and 624,384 frames, with no fallback to another direction. Kicks have their contact frame, dives their landing, and the kits come out in each nation's colours, change kits included. Matches were watched in the editor build and the packaged game, keeper dives captured on both sides. The ball, team-screen, editor, set-piece and feel tests passed, and 20 simulated matches had none stuck. Not checked: every take frame by frame on screen (the test checks the data, the screenshots show a sample), or a real controller.

## v0.14.0: real ball physics, passes that can go wrong, team management in 3D, and the game in English

**The ball.** A study of real football physics, by the Fable adviser, is now the match's ball (`PFBallPhys.h`):
- **Air.** Drag follows the ball's speed, through the drag crisis.
- **Ground.** A struck ball skids first, then rolls. The grass and the air slow it until it stops. It never rolls forever.
- **Distance.** How far it goes follows how hard it was hit: a 10 m/s ball stops after about 19 m, a 30 m/s drive after about 76 m.
- **Bounces.** A ball keeps less of its pace the harder it lands. Backspin makes it check, so balls over the top and chips sit up. Topspin skips on.
- **Weather.** Rain makes the pitch slick, so the ball runs further. Snow makes it heavy, so the ball dies.

**Passes.** An assisted pass is still aimed at your team-mate, but it slows like any other ball and arrives at his feet at a sensible pace. How far off line and off pace it goes depends on the passer's rating, the length of the pass, how close the nearest opponent is and how square the passer is to the ball.
- A good passer's 25 m ball reaches the man.
- A poor passer's ball goes short, long or wide. His team-mate has to move his feet to meet it, and an opponent can get there first.

**Team management in 3D** (the owner's pick of 15 mock-ups: behind the goal). A pixel pitch seen from behind your keeper sits in a stadium painted in your nation's colours, and the main stand holds up the flag.
- Pick a sticker up and drop it on another place to swap them; the mouse drags.
- Drag a sticker from the rack on the left onto any place.
- X opens the full picker, Y picks the best side and LB changes the formation.

**English everywhere.** Subtitles, sticker tiers (White, Bronze, Silver, Gold, Platinum, Sapphire, Ruby, Legend), pack names, results, cup and pause screens are in English. COUPE 98 and the host towns keep their names.

**Tested:** the new ball test (`-pfballtest`) passed with 0 failed. It checks stopping distances and times on dry, wet and heavy ground against the study's table (within 3%), that every ground ball up to 40 m/s stops on every surface, the skid, the launch solver, the bounce, and a 30 m/s match ball stopping at 76 m. It also fires 3,600 passes through the match's own kick: a 20-rated passer misses his man by 0.5, 1.9 and 4.2 m at 10, 25 and 45 m, and a 95-rated one by 0.04, 0.2 and 0.5 m. The new team-screen test (`-pfteamtest`) passed with 0 failed, in the editor build and in the packaged game: pad pick-up and drop, a mouse drag between two places, and a drag from the rack. Every screen was shot at 2560x1440 and 1280x720 and read for French. 60 simulated matches gave 3.15 goals a match and none stuck. Scripted-pad matches were played to full time; the longest loose roll was 6.7 s. The editor, cup (400 cups, 0 faults), pack, set-piece and feel tests passed. Not tried with a real controller.

## v0.13.0: the owner's 1998 art on every screen, portraits on every sticker, the cup, and the in-game editor

The owner's pack of 129 UI images is now the game's interface. Every file is accounted for in `Tools/wc98/ui/catalog.json`: what was cut from it, where it is drawn, or why it is left out.

**One look, drawn sharp.** Panels, buttons, ribbons and HUD boards sit on a 640x360 pixel grid and are drawn with whole pixels at 1280x720, 1920x1080 and 2560x1440. The gold lettering is the pack's own alphabet rebuilt on its pixel grid, with French accents. No words are baked into pictures: every label is live text.
- **53 painted scenes** are the backdrops, one to one at 2560x1440: ten host towns by day, evening, floodlight, overcast, rain, snow and fog, plus the dressing room, the tunnel, the press room, the TV gallery and a Paris street.
- **New:** the mouse works in every menu, and the bar at the foot shows pad or keyboard buttons, whichever you used last.

**Coupe.** Take a nation through eight groups, the last sixteen, quarter-finals, semi-finals and the final. The other matches are worked out from the sides' ratings. A knockout draw goes to penalties: stop the bar, pick a side, then dive. It is saved after every round.

**Stickers.** All 704 players have a portrait from the owner's sheets. They now look like album stickers: white paper border, plain ground, printed caption. The eight versions differ in print, and the rating is only shown in the team screens.
- **Italy** had no sheet: 22 men were made from other squads' heads in a blue shirt. **Japan** only existed as a small preview, so it is coarser. Eighteen places in eight short squads were filled the same way as Italy.

**Editor.** Change any nation, player or sticker in the game: names, shirt names, numbers, positions, ratings, formation, kits, flags, portraits, sticker prints. Export everything as one file, or import a friend's. Changes are kept outside the game's own files. See `MODDING.md`.
- An edited kit recolours the match figures by machine. The portraits keep the shirt they were drawn in.

**Play Now** has the ground, the light, the weather and both kits. Weather is a picture only: the ball runs the same.

**The match** has a new score board and clock, name plates with the player's face, coloured ribbons for the calls, and bigger dots on the radar.

**74 invented names were changed** because they were too close to a real 1998 squad player, a famous footballer or didn't fit the portrait.

**Left out or redrawn:** the World Cup trophy (an invented cup is drawn instead), the 1998 match ball, FIFA, McDonald's and console marks, crests, three-stripe trim, chevrons, real player names, and the FRANCE '98 / MONDIAL '98 banners.

**Not changed:** match animations. The figures still stand still until the owner approves takes.

**Tested:** every screen at 2560x1440 and 1280x720, plus matches in rain, snow and floodlight. The edit layer's own test passed (edit, save, reload, export, reset, import, broken files and pictures), as did 400 whole cups with no faults (2.7 goals a game). The pack odds, saves and kit clashes, 60 simulated matches (3.1 goals a match) and the passing and set-piece tests passed too. In the packaged game, with real keys and mouse: a rename and a kit colour were made, survived a restart and were seen in a match, then exported, reset and imported. A cup was played with the scripted pad through three group matches, the last sixteen and into a shoot-out.

## v0.12.0: COUPE 98 - 32 nations, the owner's new players, French menus, My Nation and the sticker album

The owner is turning the game into the 1998 World Cup with completely new art. "COUPE 98" is a working title: the official tournament name and marks are not used, and a rename is planned.

**The old pixel players are gone.** Every player is now the owner's 1998 man in his nation's kit. Nobody is animated: the owner approves every animation before it goes into the match, and none is approved yet. Players slide, dive and tackle as still figures for now. The old bodies are in git history. The referee, managers, camera crew and crowd are unchanged.
- **Change kits are a stand-in.** Only one kit per nation is drawn, so a second one is recoloured by machine for matches where the shirts clash. No pairing of two nations clashes (992 checked).

**32 nations** in their eight 1998 groups, each with its flag as it flew that summer, 22 invented players and a strength rating.

**New menus** in blue, white and red: hexagons, the tricolour cockade, print dots, a Paris skyline, French and English labels. Every screen was redrawn, and the match lettering matches. All of it is original.

**Play Now:** pick two nations from the 32 flags, then who you play, the light and the length.

**My Nation:** one side mixed from every nation.
- A win pays 520 to 1,000 francs plus 40 a goal; stronger opponents pay more. Francs buy packs. There is no real money.
- Eight sticker tiers: Blanc, Bronze, Argent, Or, Platine, Saphir, Rubis, Légende. Each adds to every attribute, from +0 to +18. Platine and up have hologram foil; Légende is full rainbow foil with rays and sparks.
- Team management on a pitch of stickers, three formations, best-team button, choice of name and shirt.
- Three packs, with the chances shown on screen. Doubles can be sold.

**Sticker album:** 704 players, a page for each nation, eight versions of each player. The portraits are placeholders until the owner's arrive: see GameData/Portraits/README.txt.

**Taken out of the menu:** the club career. Its code and data are still there.

**Tested:** 100 simulated matches (3.3 goals a match; a side four tiers stronger won 11 of 12), 60,000 packs against their stated odds, the save, every screen, two recorded 4-minute runs (first half only) and one full My Nation match with the scripted pad. Its passing was 50-53% in the two runs and 63% in the full match.

## v0.11.4: the game breathes, wider ratings, red crosses, round 5 saves, and approved animations that were never played

**Correction to the v0.11.1, v0.11.2 and v0.11.3 notes.** They said every Best was in the match. The frames were in the sprite files, but the game never played many of them: the smothers, the punch, all the skill moves, jog, burst, backpedal, shield, tired, idle, the diving header, the overhead kick, and the keeper's set, standing parry, roll, shout and conceded takes. The tip-overs were mixed in with the high catches. They are wired up now, and `-pfanimlog` counts the takes a match really draws.
- **In every test match:** jog, burst, backpedal, tired, idle, drag-back and cut (the shield in two of three); the keeper's set, roll and shout.
- **When they come up:** stepover, feint and flip-flap (the right stick), smothers, standing parries, and the conceded takes after a goal.
- **Rare:** in 100 simulated matches there were 18 diving headers, 9 volleys, 7 punches, 5 overhead kicks and 3 tip-overs. Each was also forced in a drill to check how it looks.
- **Removed:** the keeper's backpedal, because a ball is painted against his head.

**When the ball goes out, play waits 2 seconds.** The owner: "let the game breathe." The ball rolls on and the players ease off, then the corner or goal kick is set up. At a throw-in there is no cut: the nearest man fetches the ball, carries it to the line and throws.

**Red crosses.** The owner asked for these, because tackling is hard and fouls were constant. A slide of yours that would have been a foul costs a red X instead, shown small at the bottom left. With three, the next slide that reaches an opponent or his ball is a certain foul, and the count starts again. Sliding into a keeper who holds the ball is still always a foul.

**The keeper gets up with the ball and stays up.** The owner: he "falls to the ground and then waits forever to get back up."
- **The real cause:** after he had got up, he was drawn sitting on the grass until he threw it. His holding pose was the first frame of a crouched gather. He now stands hugging the ball.
- **Quicker too:** after a diving catch he is up in 0.7 s instead of 1.35 s, and he releases the ball after 1.6-2.8 s instead of 2.5-4 s.

**Twelve directions.** The pad's man moves every 30 degrees instead of every 45. Two arrow keys or a d-pad corner still give a true diagonal.

**Overalls over every head again,** in play and at restarts.

**Ratings count for more.** Every rating now plays 1.35 times as far from 62 (pace 1.2 times): a 50 plays like a 46, a 70 like a 73, an 80 like an 86. In the same 100 simulated matches, before and after:
- A side two tiers down won 2 of 19, against 7 of 19.
- A side three tiers up won by 3.4 goals on average, against 1.9.
- There were 2.9 goals a match, against 2.7, and the biggest score was 7, against 8.

**The game is slower.** NORMAL is 8% slower (0.82, was 0.89). SLOW is 0.74 and FAST is 0.95.

**Round 5 Bests:**
- **One-hand dives:** the top hand, the stiff right arm, and the low reflex stop. He uses them at full stretch or when he is beaten. They push the ball wide and never hold it.
- **The punch:** used on a cross when an opponent is within 4 m.
- **Two get-ups:** from the flat lie, and from the curled one after a catch. They replace the round 1 get-up and are used after a parried dive as well.

**Play test.** Three 8-minute matches, before the final fixes to the holding pose and the rare actions:
- **Camera:** the ball stayed within 0.73 of a half screen.
- **Pad passing:** completion was 57-59%, a little lower than v0.11.3's 62-69%. Watch this.
- **Tackles:** the pad's man was tackled 5-6 times a match.
- **Scores when last logged:** the pad's Chelsea led Hartlepool 5-0, and the pad's Oxford led Arsenal 1-0.

## v0.11.3: a calm camera, twelve distinct cameras, ratings that matter, easier passing, new keeper saves

**The camera no longer makes you seasick.** The owner said it "is moving really weird. It's not staying centered. It's moving way too much ... and it's not keeping up."
- **Why:** the v0.11.1 camera chased the ball's own velocity, which jumps at every dribble touch, then hard-clamped the ball into view. So it lurched and lagged at the same time.
- **Now:**
  - It frames the man on the ball (his position and running direction), not the ball bouncing off his boot.
  - The point it frames is smoothed, and there is a small dead zone, so a touch or a feint doesn't move the picture.
  - It follows on a critically damped spring: no overshoot and no whip, and it's quick enough that a long ball stays in view.
  - On a long kick it frames no more than about half a screen ahead of the ball. Before, a kick could cut the camera to the landing area with the ball off screen.
  - It cuts instead of panning when the play is clearly off screen (a restart, a replay), as on TV.
  - LOCKED ON BALL follows the ball itself, with no lead. LOOK AHEAD no longer swings round at every opposition pass.
- **Measured** over the last hour of the play test (six 10-minute matches):
  - The ball sat on average 11–12% of a half screen from the centre.
  - It never left the middle of the screen; the worst moment was 0.69 of a half screen, against 2.7–3.7 at every long kick before the fix.
  - No pan went faster than the limit.

**Twelve cameras that really differ.** The owner: "they all look the same." Press **Tab** (or **View**) in a match to cycle them; they are also under OPTIONS > CAMERA:
- BROADCAST (the default)
- Six more zoom levels: MINI ZOOMED IN, ZOOMED IN, CLOSE-UP, MINI ZOOMED OUT, ZOOMED OUT, TACTICAL
- LOOK AHEAD (11 m toward the goal you attack)
- HIGH VIEW and LOW VIEW (the ball sits well low or well high on the screen)
- STEADY (LESS MOTION): a wide dead zone and a slow, soft follow
- LOCKED ON BALL

**Ratings matter again.** The owner: "What happened to the ratings ... really bad players and really great players being on different levels?" v0.10.5 had squeezed pace to about a 10% gap.
- Top speed now runs from 5.0 to 8.6 m/s, and sprint from 7.4 m/s (a 45-pace player) to 10.0 m/s (90 pace). An elite winger visibly outruns a weak full back, without being uncatchable.
- An elite runner keeps more of his burst.
- A heavy-touch player knocks the ball further ahead and loses pace dribbling. A glued dribbler keeps his.
- A good passer's ball is crisper.

**You stop getting stopped everywhere.** The owner: "It just feels really hard to move the ball, pass the ball. I'm getting stopped everywhere I go."
- **Ball-nicks:** the free "nick" that took the ball off your dribbler whenever a defender's foot came near now depends on the defender's tackling. It needs a closer foot, and it rarely happens to a good dribbler.
- **Tackles:** they win less often against you. A beaten defender stays beaten for longer, and AI defenders wait longer between attempts.
- **The press:** the jockeying defender stands off a little further (1.4 m), still within tackling reach. The "squeeze" man who shut your nearest pass sits further off and is only recruited from close by. The cover man is back at 7 m.

**Passing is easier.**
- The pass picks a team-mate in a wider cone: 30°, then 60°, then 95° for a man within 25 m.
- A defender near the lane no longer pulls the pass away to someone else.
- A quick tap goes short, to the nearest man.
- An opponent can't cut out a pass in its first 3 m.

**Keeper dives fixed.**
- The new keeper's "high dive" sometimes played a standing parry. It now always dives.
- The tip-over dives were drawn facing the wrong way. They now go the way he dives.
- Painted balls are removed from every take.
- After a dive he now gets up with a real get-up, instead of popping upright.
- Every one of his dives now lands, lies and gets up on the right frames. Before, only one take had its timing.
- **A held ball stays in his gloves.** Before, it was drawn at standing chest height, so after a diving catch it floated a metre above him as he lay on the grass. The atlas builder now writes hand anchors for the new keeper (`PK1_hands.json`), covering every dive, smother, get-up, catch and hold frame.

**The round 4 keeper Bests are in.** The owner wanted the dive to start with a big step off the right foot, so every dive now starts that way:
- **High dives:** the arching top-corner dive, and the two-hand diving parry.
- **Low dives:** the collapse, the step-and-dive catch (27 frames), and the long low dive.
- **Other keeper work:** five new smothers (the K-block and four more) and the tip-over with two crossover steps.
- **Outfield:** the high-knee drag-back joins the round 2 one.

The dives that started in the air are retired.

Cut, high catch, punch and get-up had no Best in round 4. The get-up is still the round 1 take, and round 5 is in the casting gallery.

**Play test: three hours.** 18 ten-minute matches were played with the pad side driven by a test bot, across every tier, with a fix and a rebuild after each hour:
- **Your passes:** completion rose from 31% (before) to 29–63% after the first hour's fixes, then 47–75%, then 62–69%.
- **Losing the ball:** your man was tackled a few times a match, about 1–6 in each block (3–8 after the advisor review, while beating 5–8 tackles).
- **Ratings:** with the pad on the stronger side, Arsenal beat Hartlepool 10-1 and Chelsea beat Hartlepool 8-1. Watch this: the pad's side won most matches whatever the tier (Oxford 2-0 Arsenal, Grimsby 6-2 Chelsea). The test bot plays sharper than the AI, so a person may find it harder.
- **Kits:** every club's kit was the right colour in every still.

**Advisor review.** A second model reviewed the whole release before it shipped, and every point it raised was fixed:
- **Camera:** it now resets after every jump (replay, kick-off, second half). STEADY sits less wide. LOCKED ON BALL and LOOK AHEAD were fixed (above).
- **Balance:** it warned that the anti-tackle changes stacked up to "too easy". Defenders now stand closer, a heavy touch can be nicked, the sprint gap is narrower, and a man in the lane can block a pass from 3 m.

## v0.11.2: the round 3 animations in the game

**Your 16 round 3 Bests are in the match.** The player model now uses:
- the picked run, sprint, jog, burst and backpedal
- the two dribbles
- the stepover, feint and flip-flap
- the cross, long pass and two passes
- the two keeper set positions

The round 2 run, sprint and dribble that stood in until now are gone.

**Coming next (round 4):** the actions with no Best are being remade with research and in-house A/B checks before you see them. These are the drag-back, the cut, the keeper's high catch and tip-over, and a longer diving catch that starts with a big right-foot step. No takes will show a ball.

## v0.11.1: a faster camera, twelve camera presets, and the new player model

**The camera keeps up with the ball.** The owner: "the camera is really slow now." Since v0.10.3 the pan was capped at 900 screen px/s, so a long ball left the camera behind for a second or more. The cap is now 2,600 px/s, rising to twice that as the ball nears the edge of the screen. Acceleration goes from 2,600 to 9,000 px/s², and the spring is stiffer. The ball can never leave the middle 84% by 76% of the screen.

**Twelve camera presets.** Press **Tab** (or **View** on a pad) during a match to cycle them. Each shows its name for a moment, and the choice is saved. They are also under OPTIONS > CAMERA:
- **Zoom levels:** TIGHT, CLOSE, MINI ZOOMED IN, STANDARD (the v0.11.0 view), MINI ZOOMED OUT, WIDE and TACTICAL.
- **Framing variations:**
  - LOOK AHEAD and CLOSE LOOK AHEAD frame further toward the goal the side on the ball is attacking.
  - HIGH VIEW puts the ball lower on the screen, so more of the far side shows.
  - LOW VIEW puts the ball higher.
  - LOCKED ON BALL follows the ball with no easing.
- **Choosing one:** `-pfcam=N` picks a preset from the command line.

**The new player model is in (preview).** Every outfield player is now character 1 of the NOV 28 pack (`P01`), and every keeper is his keeper (`PK1`). All 113 animations the owner marked Best in the two casting rounds are included. The old bodies are no longer drawn; `-pfbody=N01 -pfkeeperbody=NK1` brings them back.
- **Standing:** outfield players use the pack's own stance in each of 8 directions.
- **Kits:** shirt, sleeves, shorts and socks are keyed, so every club's kit recolours the new model.
- **One direction only:** each take is drawn facing one way, so it is shown, mirrored where needed, whichever way the man faces. A player running at the camera is drawn side-on until the 12-direction versions are made.
- **Stand-ins:** run, sprint and dribble have no Best yet, so a round 2 take stands in for each until one is picked.
- **Build:** `Tools/pipeline/build_c1_atlas.py`.
- **Variety:** when an action has several approved takes, each player uses his own one. For example, six shots now rotate.

## v0.11.0: English football, new menus, mods

**92 English clubs in four divisions.** From the owner's NOV 28 art pack: Premier League 20, Championship 24, League One 24, League Two 24, each club with its new badge (`GameData/Badges/C001-C092`) and the four league emblems (`GameData/Leagues`). Clubs carry the pack's made-up names (no real club names appear on screen), invented cities and grounds, and kit colours from the pack's mapping. Promotion and relegation run 3/3/4 between the divisions. Rebuild the data with `Tools/pipeline/build_clubs_92.py`.

**Manager career.** Every club now starts with a 24-player squad of made-up players (`GameData/Squads`). Starting a career offers **Starting squads** or **Random regens**, then a club picker with a tab per league (or a random club). Career mode stays endless: players retire and regens take their places. Careers saved before v0.11 won't load (save version 3).

**Mods.** A `Mods` folder next to the game (or `-pfmods=<dir>`) overrides any club's name, short name, badge, kit colours, city, ground, league and starting squad without rebuilding. Broken files are logged and skipped. The guide is `MODDING.md`, with examples in `docs/mod_examples`.

**New menus in the ISS Deluxe style.** Every front-end screen was rebuilt with the owner's UI art (`GameData/UI/nov28`, `Source/ProperFootball/Private/PFMenuKit.cpp`): title, main menu, friendly team select (P1 / CPU cards), options, pre-match, pause, full time, and every career screen. The manager hub follows a classic manager-mode layout: menu column, budget and board panel, next match card, team strength bars, last 5 results, inbox and a scrolling results ticker. `-pfmenushots` saves a screenshot of every screen (`ArtWork/menus_v011`).

**Fixtures:** clubs alternate home and away. The old rule gave a club every first-half league game at home, or every one away. Now no club plays more than 2 home or away games in a row.

**New player model (in progress):** 40 PixelLab takes per action are being made for character 1 of the new pack (45 field-player and keeper actions) and shown to the owner for approval. The match still uses the old player sprites until the approved takes are in.

## v0.10.5: a fair race, and a 2-hour play test

**The other side no longer runs away from you.** The owner: "the other team is way faster and sprinting really hard ... It's really hard to play." There were three causes:
- **Pace spread:** since v0.9.2 a player's top speed ran from 3.0 to 9.9 m/s on pace alone, with up to +30% sprint on top. An elite club's forward sprinted at about 10.3 m/s against a lower-league defender's 6.9. Top speed now runs 5.6 to 8.3 m/s with a +14-22% sprint, so pace still tells, but by about 10%, not 50%.
- **Sprinting:** the AI's chasers sprint on their own, while the pad's man only sprinted with the button held. He now sprints the same way whenever the stick is pushed fully and the ball isn't at his feet. He doesn't sprint after a ball he has just kicked: in the play test he chased down his own passes, which caused 47 of 72 "lost" passes in one match. On the ball, the button still decides.
- **Through-ball burst:** it is capped at 10.8 m/s (was 13.5; the play test saw AI runs at 12 m/s).
- **Measured** (`PFSPEED` log line, pad as Bury against Arsenal): before, Arsenal's outfielders averaged 6.3 m/s against Bury's 4.5, with bursts to 13.1 m/s; after, the gap is about 15%, with a top speed of 10.8.
- **A/B:** `-pfoldpace` brings back the old spread, sprint and burst.

**Play test:** 8 matches of 15 minutes (about 2.5 hours), half with the scripted pad on the home side. Reviews are in `ArtWork/playtest_v105/REVIEW_A.md` and `REVIEW_B.md`. Fixed:
- **Dark kits clash:** two dark shirts now count as a clash whatever their hue. Barnet's black against Chelsea's royal blue drew as two sets of dark silhouettes, so now Chelsea change.
- **Keepers:** each keeper is now checked against the other side's outfield kit too, not only the other keeper. Chelsea's black keeper looked like one of Barnet's men.
- **Sweeping:** a keeper now sweeps a through ball only inside his own box, and only when clearly first (by 0.35 s). One was caught 20 m out with his goal empty.
- **Referee:**
  - He steps out of the ball's path when play comes within 4 m (he stood in the passing lane).
  - His yellow (or green or red) change kit now recolours the black kit's red trim too. It had left a maroon streak down the shirt and maroon collar and cuffs.
  - Both keepers' kits now count in his clash check (black referee against a navy keeper).
- **Score plate:** now nearly opaque (86%, was 62%). A player and an ad board showed through between the digits.
- **"GOAL KICK" banner:** its letters now land right to left, so it no longer reads "GOAL" for two frames.
- **Coaches:** they now stand 2.6 m behind the near touchline (was 1.2 m), where they were drawn over the line.
- **Stadium log:** the "material missing" line now says "3D ground (painted plate off)". It was never a fault.
- **Play-test tools:** `Tools/ue/playtest.sh` now takes `home:away+pad` pairs, and `Tools/pipeline/rec_gifs.py` skips a half-written frame.

## v0.10.4: one clock, a proper wall, true kit colours, the last off-style takes

**One clock.** v0.10.3 showed a count-down (1:02) over a match-minute tag (27'), two times that meant different things. Now there is one clock: the match time counting up like a broadcast ("67:12"). It holds at 45:00 / 90:00 through the hidden added time, with "+N" beside it in blinking orange ("90:00 +2"); the last 10 real seconds of normal time are red. The stadium's big screen shows the same time.

**Free-kick wall.** The wall stood 0.62 m apart on one line and drew on screen as a single-file "totem" with stacked heads. Now the men stand 0.95 m apart, every other one half a step deeper, each turned slightly towards the ball, so each body reads on its own.

**Kit colours** (the sprite material, `Tools/ue/make_assets.py`):
- **White socks:** most sock pixels sit in the art's 0.78 shade band and the far leg in the 0.55 band, so white socks drew grey. Shadows now ease off on light kits, so white keeps only a soft shade.
- **Dark kits:** a very dark kit is lifted towards its menu-jersey tone, keeping the hue. Kerrsden's 2005-06 redcurrant (the Arsenal slot) drew dark brown and now reads wine red.
- **Mid-tone kits** are shaded a little less hard too.

## v0.10.3: atmosphere, fans, a more exciting match, one art style and the feet-first slide

The owner asked for "the atmosphere more fun, the fans more fun, the match to feel a little bit more exhilarating". A Fable advisor studied a full ISS Deluxe match, including its sound, for the first time (`fable_iss_advice_v3`). We took design only: no ISS art, sound or music is used. `-pfoldatmos` brings back the v0.10.2 crowd, HUD, grass and whistle for A/B (with it the sim gives v0.10.2's numbers exactly).

**The crowd follows the attack**
- **Three crowd levels:** the match now has a crowd heat of calm, mid or loud.
  - **Loud:** the attacking side has the ball (or the last touch) within 30 m of the goal line. It also goes loud for 1.5 s after any shot, for 2 s after a parry or a shot off the woodwork, at corners and at free kicks within 30 m, and for the whole goal show.
  - **Mid:** for 30 s after a goal's kick-off, while a penalty is waited on, while the clock shows 0:00, and in the last 30 s of a half with one goal or less between the sides.
  - **Calm:** 0.5 s after the keeper catches it, and at any other whistle.
  - **No flicker:** loud stays on 2.5 s after the ball leaves the zone, and a swell lasts at least 3 s.
- **Sound:** the crowd loop plays at 0.45, 0.7 or 0.9 of its old level. A new brighter, denser roar (`crowd_roar_loop`) fades in on top when it is loud. The mix moves 2.5 a second up and 1.5 a second down.
- **Sim:** loud 43% of open play (ISS 40%; target 35–45%), 28 swells a match, median swell 3.7 s, mean calm gap 7.4 s. New log line: `PFSIM crowd`. Tuning switches: `-pfheatzone=` and `-pfheatexit=`.
- **Chants:** in calm spells (calm for 3 s, then a restart or 20–40 s), one of three loops starts at about half the calm level: claps on a 0.55 s beat with a drum, a low horn drone, or a sung "oh-oh". It fades out in 0.4 s when the crowd goes loud and never plays during a goal.
  - When the home side leads, chants come twice as often and last 1.5x longer.
  - When a side is one goal down in the last 30 s, the clap chant plays 15% faster.
- **New sounds:** all synthesised by `Tools/ue/synth_audio.py`. The roar is our own PixelLab crowd loop layered and brightened, plus synthesised voices. The others are `crowd_clap` (a 2.5 s round of applause), `chant_clap_loop`, `chant_horn_loop` and `chant_ohoh_loop`. They are imported to `/Game/PF/Audio` and the loops loop seamlessly.

**Fans that never stand still**
- **Pumping arms:** some fans always stand pumping both arms, two frames on a 0.7 s cycle, each on his own offset: 1 in 7 when calm, 1 in 4 at mid, 1 in 2 when loud.
- **Standing rows:** when it is loud, the front two rows of the stand nearest the ball get up. The near-touchline stand's front two rows always stand.
- **No more T-pose (screenshot fixes 2/3):** the "no!" frames are staggered up to 0.6 s per fan, and only half the fans go hands-on-head (the rest drop their head into their hands). Fan 0, whose arms-straight-out frame read as a T, and the back views never use those frames.
- **At a goal:**
  - The cheer ripples out from behind that goal at 20 m/s.
  - The scorers' end flies big flags (3x size, 4 frames at 8 Hz, about every 10 m along its second row).
  - Its front rows hold scarves overhead in the club's colours.
  - The party lasts 9 s (was 5).

**Near misses and saves are events**
- **Near miss:** a shot past the post by under 4 m, or under 1.5 m over the bar, gets a crowd "ooh", the shooting side's fans clutch their heads, the shooter holds his head for 1 s, the camera shakes 3 px, and the crowd stays loud through the whistle (0.5 a match in the sim).
- **Post or bar:** a 0.06 s freeze, a 6 px shake, and applause 1.5 s after the "ooh".
- **Diving save:** a 0.05 s freeze. A catch gets applause; a parry keeps the crowd loud for 2 s while the rebound is live.
- **No more dark SAVE! box:** it is now small "SAVE!" letters rising over the keeper for 0.8 s.

**Clock and added time**
- **Count-down clock:** the clock counts down each half in real seconds (`2:30`). The last 10 s are red. At 0:00 it holds in red, blinking at 2 Hz. The big screen counts down with it.
- **Hidden added time:** +3 s a goal, +2 s a booking, +1.5 s any other foul. That total is held to 6–25 s (for a 150 s half), then 0–6 s of chance is added. The existing "let the attack finish" rule (8 s at most) still applies after that.
- The goal card keeps match minutes ("67'").

**Banners**
- **Full-width band:** banners are a translucent blue-grey band across the screen, 8% of its height, centred 38% down. The letters fly in from the right 40 ms apart.
- **Flashing:** FOUL, cards and PENALTY flash red/purple at 2 Hz.
- **How long they stay:** fouls and cards 2 s; throw-ins, corners and goal kicks 1 s.

**Goal show**
- **Scorer and tally:** the scorer's name and his tally ("ASHCROFT  1 GOAL") sit under the GOAL letters from 0.6 s.
- **Colours:** the letters cycle gold, white and orange at 6 Hz.
- **Longer replay:** the last 5 s at 1x, so you see the build-up, then the final 1.2 s again at 0.5x (was 2.4 s at 0.7x). The recorder now keeps 6.25 s and the radar stays on.
- **Length:** the show runs 12.7 s (was 9.7) and can still be skipped after 1.5 s. The crowd stays loud throughout, then at mid for 30 s.

**Half-time and full-time scenes**
- **Half-time:** "HALF TIME" for 2 s, then the players walk off toward the tunnel side for 4 s with the HUD hidden, a fade, and the first half's stats over the dimmed ground. A button skips it after 7.5 s; it ends by itself at 11 s. The pitch fades up for the second half.
- **Full-time:** "FULL TIME" for 3 s, the score on the band for 2 s, then "<TEAM> WIN" or "DRAW" for 1.5 s.
  - The winners celebrate and the losers hold their heads, and the camera eases to the winners.
  - The home crowd roars if the home side won, and groans if it lost.
  - The result table is now drawn over the final scene, dimmed, instead of a menu backdrop, and each side's scorers list scrolls when it has more than four.

**The match**
- **More goals from close chances:** an AI shot struck inside 12 m on target now beats the keeper outright 45% of the time, or 65% when he isn't set (moving, mid-action, or off the shot's line). Long shots are unchanged. Tuning switches: `-pfbeatset=` and `-pfbeatunset=`.
- **Keeper holds longer:** the keeper now holds a catch 2.5–4 s before releasing it (was 1.4–2.6), so the crowd has a calm spell between swells.
- **Last-minute push:** a side one goal down in the last 30 s pushes its shape 5 m higher, and the crowd stays at least at mid.

**Screenshot fixes**
- **1: rating numbers:** the numbers over players' heads are off in matches. Ratings stay on the name band.
- **4: throw-in official:** the assistant stands 2.5 m along the line from the throw-in taker, not on his spot. Officials now keep moving during restarts.
- **6: top-left score:** the score fades to 35% when a player runs under it. "57 OVR 68" moved to the pre-match card.
- **7: radar:** the radar is 12.5% of the screen height (was 19%) and at most 31% of its width (was 36%).
- **8: mowing stripes:** one light-dark pair is now 2 m (was 1 m).
- **9: run-off:** the grass outside the lines is one flat, darker green.
- **10: stand shadow:** a hard-edged band with one 0.6 m checker-dithered step, 28% darker (it was a soft 2.5 m gradient). This is in `M_PFPitch`, rebuilt from `Tools/ue/make_assets.py` (pitch material only).

**Play test v1.0.3b fixes (`ArtWork/playtest_v103b_review/REVIEW.md`)**
- **E05 goal celebrations:** the scorer (for an own goal, the attacker nearest the ball) sprints up to 30 m to the nearest corner flag, or to the near touchline in front of the crowd when the flag is far. The three nearest team-mates chase and mob him in their own celebrate takes, the rest of his side jog over (within 30 m) or head back, and his keeper walks back to his line. The beaten side hold their heads (staggered), then walk slowly back, stopping now and then with hands on head. Before, the run stopped after 12 m under the GOAL letters, only one or two mates reached him, and everyone else froze. The live part of the show is 1 s longer (replay from 6 s).
- **E04 keeper dive:** a diving keeper is no longer handed the standing high-catch clip mid-air (that was the upright pop). A held dive lands, lies on the ball for 0.6 s, gets up with the owner's `gk_getup` take over 0.55 s, then stands hugging it.
- **E09 off-ball play:** a third defender closes the carrier in the passing lane to his nearest team-mate, the cover man sits 5.5 m goal-side (was 7), and a marker tracks a runner flat out. Players in their place shuffle a couple of metres (each on his own slow cycle), so nobody stands still for long. At throw-ins, goal kicks and free kicks the side taking it spreads into its shape on the ball, and everyone jogs there at up to 0.75 of their pace (was 0.6).
- **E08 camera:** pans are capped at 900 px/s at 1080p (up to 1.4x only while the ball is about to leave the screen), with eased speed changes of at most 2,600 px/s each second. A ball in the air is framed between where it is and where it lands; a rolling one is led by 0.45 s. The goal replay cuts to its first frame, then pans under the same cap.
- **E01 referee kit clash:** when either side's shirt is dark, the officials' black shirts are recoloured at load to yellow (green if a side wears yellow, red if both). Hair, skin, shorts and socks are unchanged. Test hook: `-pfrefkit=1|2|3`.
- **S08 floating referee:** the officials' run cycle never advanced, so every running frame was `run_contactR`, whose east/west view is drawn 16 px off the ground. They now step through the cycle, and every locomotion frame is lowered so its lowest pixel sits on the pivot (players' runs keep up to 2 px of bounce). This also fixes the camera-facing player frames that floated.
- **E06 / E11 score:** the HUD and the goal card show the new score from the moment the ball goes in. The card is smaller (11% of the height, was 16%), sits in the top band, and fades after about 1 s so the celebration can be seen.
- **E02 score plate:** a dark translucent plate with stepped corners sits behind the top-left badges and score.
- **E10 clock:** the count-down stays (as chosen in the ISS study above). Under it, a small match-minute tag ("67'") uses the same minute as the goal card, events and half-time sheet. In added time it reads "45+1'" / "90+2'" in orange while the clock holds at 0:00, and goals and red cards in added time are logged that way.
- **E03 names:** friendly squads draw names from their club's own seed, so clubs no longer share the same few. There are no repeated surnames in a squad or in a match. Real players' surnames are gone (Vidic, Petrov, Bellamy, Costa, Rossi) and the pool is about twice as big.
- **E13 replay:** the score stays on screen through the replay. REPLAY moved to the top right.
- **Not done:** E07 (empty goal in a replay): not confirmed in live play. E12 (HUD over the bottom of the pitch): not in scope. Career squads keep their saved names, so two players in one career match can still share a surname.

**Checks**
- **20-match sim:**
  - **Before:** 2.40 goals a match, 14.4 shots, 0 stuck.
  - **After:** 2.75 goals, 13.9 shots, 0 stuck; crowd loud 43%.
  - **After the play-test fixes:** 2.90 goals, 16.6 shots, 0 stuck; crowd loud 46%.
- **Test hook:** `-pfhalflen=S` sets the friendly's half length (for clock, half-time and full-time captures).
- **Not done:** voice calls (item 9). Anything that needs new sprite art.

**The feet-first slide (owner's pick)**
- The owner's Best from the new slide page (slide5 take 21): he runs in, plants, sits down onto his hip with his torso upright and skids boot first, the lead leg straight out along the grass, one hand planted by his hip. It is drawn on a hand-laid skeleton (`Tools/pixellab/slide5.py`) and is side-on only (the game draws slides east or west).
- In game the slide starts at the take's drop (frame 3 of 12), so the run-in doesn't flash past; the skid holds for most of the tackle.
- The turf thrown up by slides and keeper landings drew as pale grey-white specks (its colours were linear values); it is now dark turf green and earth brown.

**One art style in every direction (owner: "the art style starts to change... on some of the different directions")**
- A style audit measured and eyeballed all 445 approved takes against each direction's base rotation (`ArtWork/audit_v103b/STYLE.md`, sheets in `sheets/`).
- The root cause: the a030 and a060 base rotations (and their mirrors) had a blank pale face and a red eye bar on both bodies, and every take in those directions started from them. Their faces were redrawn on PixelLab.
- 154 takes were redrawn in the base style. Mostly they were repainted on the take's own skeleton from the repaired base frame, so motion, timing and contact frames are kept. Facing faults (north and a150 kicks turning side-on, a030/a060 kicks swinging back) were redrawn from the approved east take's motion turned to the view. The cartoon heads, dark eye bands, lime shorts and flat skin of the earlier regenerations are gone.
- Pink-red key leaks on hands, knees and white shirts were recoloured, and the dejected hands-on-head shirt no longer draws maroon. 10 single frames were repaired (arm smears, ghost legs, a ball in the hand).
- Still off (5): corner_17 a030, corner_08/12 a150 (a raised fist reads as a ball), and the keeper's gk_goalkick2 a030/a060 (kept as before).

**Play test (12 matches, about 3 hours of AI v AI with recorded bursts)**
- First pass, 8 matches (`ArtWork/playtest_v103b_review/REVIEW.md`): 26 findings, fixed as listed above and below. Second pass on the fixed build, 5 matches (`REVIEW2.md`): the pink kit leak, floating referee, keeper dive, score plate, replay score and missing keeper are confirmed fixed, and the celebration, score update and goal card were checked live with `-pfpresshots`.
- The top-left score now fades only to 70% under a passing player (35% made it unreadable once it had a plate).
- `Tools/ue/playtest.sh` retries a match whose editor hangs at start-up (it happened while other heavy jobs ran).
- Sim, 20 matches: 2.90 goals and 16.6 shots a match, 0 stuck (v0.10.2: 2.40 goals).
- Not fixed yet: the free-kick wall stands in single file, there are two clocks (count-down and minute tag), white socks read grey on the far leg, and Arsenal's red draws maroon.

**PixelLab:** $91.71 this round ($270.45 → $178.74): the slide pages, the sprite audit, the style pass and its second round.

## v0.10.2 (2026-11-28): round 3 picks in the game, feet-first slides to pick

The owner marked round 3. Every take marked Best is now built in all 12 directions and played in matches. The owner rejected every slide take as a head-first dive, so there are new feet-first takes to pick.

**Round 3 picks in the game (39 takes, 12 directions each)**
- **Passes:** a ground pass under 22 m plays one of the 2 short-pass takes; a longer pass plays one of the 3 long driven passes; a through ball plays the through-ball take.
- **Crosses and corners:** a cross from the wing plays one of the 3 cross takes, a corner one of the 7 corner takes, and any other lofted ball a long pass. The ball still leaves on the clip's strike; each take's strike frame is measured per direction.
- **Shot blocks:** up to two defenders standing in a shot's path (1–9 m out, within 2.2 m of its line) throw one of the 10 block takes.
- **Jockeying:** a defender within 4.5 m of the man on the ball, below 4 m/s, jockeys side-on.
- **Stopping:** a run braking from above 5 m/s plays one of the 2 stop takes over 0.5 s.
- **Turning back:** when a player turns back on himself at speed (more than 120 degrees within about 0.3 s), the turn take plays from the direction he was running.
- **Keeper:**
  - Goal kicks use the new goal-kick take, punts the 2 new punt takes, and walking with the ball the carry walk.
  - After a missed dive, the keeper gets up with one of the 5 get-up takes, now 0.7 s.
- **How each direction was drawn:** the prompt names the direction he faces, and any direction with a drawn ball or raised hands was re-rolled automatically. The direction the owner approved keeps the exact approved frames.
- **Bigger atlas:** the outfield sheet is now 8064 px wide. The build gate also covers the new kicks.

**Feet-first slide tackles (23 takes to pick)**
- **Why the earlier takes failed:**
  - The first set read "tackle" as a head-first dive.
  - A second, text-keyed set had him sitting with the lead leg kicked up in the air, and the owner rejected it too.
- **How the new ones are drawn:**
  - Every frame is posed on a skeleton laid out by hand (`Tools/pixellab/slide4.py`), and PixelLab only paints the player onto it.
  - **The sequence:** run in, plant, drop onto the left hip, then slide with the lead leg straight and flat along the grass in front, boot first. The trailing leg is folded flat under him, he leans back on his left hand, and his right arm is up for balance.
  - **Checked on stick figures before generating:** the hip is 5 cm off the grass and the lead boot 2 cm.
  - Six variations of lean, arm and tuck.
- **Where to pick:** the takes are at the top of the round 3 gallery. Slides keep the current art until one is picked.
- **Cleanup:** a ball painted at the boot in 332 frames of the produced directions was found by colour and inpainted out (`Tools/pixellab/inpaint_feet.py`). Balls painted into the keeper's hands in 33 frames of his carry walk, punts and goal kick were inpainted too, since the game draws its own.

**Checks**
- **Build gate:** passes on every frame of the new kicks, jockey, stop and turn.
- **20-match sim:** 2.40 goals a match, 14.4 shots, 0 stuck.
- **Live match:** screenshots of a match show every player drawn from the new 8064 px sheet.
- **Cost:** about $65 on PixelLab across v0.10.1 and v0.10.2 (balance $270.45, from $335.86 after v0.10.0).

## v0.10.1 (2026-11-28): clean sprites, real kicks, steady runs

The owner saw a second ball on players' feet in some directions, players raising their hands while running, and shots and passes that didn't read. A Fable advisor recorded matches and went through every frame. These are its findings and the fixes.

**No balls on the sprites**
- **Dribble:** the generated directions had a ball painted in. A v0.10 rule that spared "lit knees" let warm-coloured balls through.
  - That rule is narrowed: a round blob at foot level is always removed.
  - The dribble was redrawn in five directions with prompts that never mention a ball (naming the football made PixelLab draw one).
  - Leftover cream specks at boot level were removed.
- **Throw-in:** the ball held overhead was inpainted out; the game draws its own ball in his hands. The 150-degree throw-in (a bar held overhead) is no longer used; the nearest good direction is drawn.
- **New build gate:** `Tools/pipeline/anim_gate.py` now fails the build if any frame has a ball-like blob or a detached piece. It passes with 0 flagged frames.
- **Round 3 takes:** balls drawn at the feet in 96 frames (passes, crosses, corners, dribbles) were inpainted out. The gallery was re-recorded.

**Runs**
- **Hands over the head:** the sprint from behind and the 120-degree sprint ran with arms overhead. Every broken direction of run, sprint, walk and dribble was regenerated:
  - **Prompt:** "arms bent at ninety degrees, close to the ribs, hands never above the shoulders", naming the way he faces.
  - **Picking:** three to five tries each, scored automatically and checked by eye.
- **The 60-degree stick:** the stick above the head in the 60-degree run, walk and sprint came from PixelLab's turn step. Turns are now re-rolled until the figure is no taller than the original.
- **No flicker between run and sprint:** sprint starts at 90% of top speed and stops at 80%, held at least 0.25 s. Walk/run and dribble/run switch with ±0.3 m/s of slack.
- **Feet on one ground line:** feet now sit on the same line in every direction. They differed by up to 8 px, so players hopped when they turned.
- **Shirt shade:** it now matches across directions; a white kit turned grey in one view.

**Shots and passes**
- **The ball leaves on the strike:** before, it left from a crouch about 0.3 s before the leg swung, because the contact frame was taken from one direction for all seven. Each direction now has its own contact frame.
- **Visible wind-up:** the back-swing frames lead into it, and a charged shot holds the top of the back-swing.
- **Follow-through:** it plays for at least 0.15 s even when he's moving.
- **Regenerated directions:** every direction of shot, pass, volley, tackle, header, chest control and throw-in that kicked the wrong way or broke apart was regenerated, with the facing named in the prompt. The headers are now jumps with arms out for balance, not star jumps.

**A/B**
- **Switches:** `-pfbodyab` draws the home side with the v0.10.0 art and rules and the away side with v0.10.1. `-pfanimdrill` runs one player through every direction and kick.
- **Measured:**

| | v0.10.0 | v0.10.1 |
|---|---|---|
| Balls on frames | 11 | 0 |
| Ground-line spread | 8 px | 0 |
| Ball release vs strike frame | 0.14–0.29 s early | on the frame |

- **Sim:** 20 matches, 2.05 goals a match, none stuck.

## v0.10.0 (2026-11-28): slower game, attacking runs, cross bar, set-piece aiming, keeper handling, goal show, finished stadium, 27 bug fixes, round 3 of animations

**Pace**
- **GAME SPEED option:** Slow, Normal or Fast. Normal is 15% slower than v0.9.9; Fast is the old pace.
- **Kicks you can see:** the pass and shot wind-ups were squeezed into 0.19 s. Now the wind-up shows while you hold the button, the contact frame holds, and the follow-through plays at the take's own pace. A pass reads in about 0.34 s and a shot in about 0.55 s. The ball still leaves on contact.

**Attack**
- **Shape in possession:** the team pushes up as a block. Wide mids go up the touchlines when a centre mid has it; the strikers split along the last defender; two team-mates always show for a short pass.
- **Runs:**
  - **Types:** in behind and into the channels (held onside until the pass), overlapping full-backs, third-man runs, and one-twos.
  - **Your team:** they now go even when you're closely marked.
  - **Holding A** sends a striker in behind.
- **Effect:** off-ball runs went from 16 to 68 a match, and passes received behind the back line from 0 to 2.
- **X is a power bar.**
  - Tap: low, to the nearest man you aim at.
  - Middle hold: head height, to the penalty spot.
  - Full hold: high, to the far post or the far winger.
  - A ring shows who you're picking.

**Set pieces**
- **Throw-ins:** the thrower holds the ball over his head. A dotted line on the grass shows where it will land and a ring marks the man who'll get it. Tap A throws short; hold A to throw further. Three team-mates come to offer.
- **Goal kicks, corners, free kicks and penalties:** an orange arrow on the grass at the ball. The stick aims it; Y and X raise or lower the height (one to three chevrons: low, medium, high); hold B for power and release to kick. A taps it short.
  - **Free kicks:** pointed at goal within 35 m, B is a shot, with aftertouch curl.
  - **Penalties:** aim between the posts. Past the red 80% tick, a high one goes over. The keeper guesses a side.
  - **Goal kicks:** the keeper still steps back four paces and runs up.

**Keeper and the ball**
- **Ball in his gloves:** after a save the ball sits in his gloves through the catch, lying on it, getting up, walking and the throw. The free ball is hidden.
- **Smaller ball:** about 9 sprite pixels across (11.5 before).
- **Rest after actions:**
  - **Keeper dives:** after a missed dive he stays down about 1.25 s, then gets up using the end of his approved dive. A catch takes 1.05 s and a parry 0.75 s.
  - **Outfield:** falls take 1.55 s, a slide that misses stays down longer, and a hard stop shows a plant frame.

**Goals**
- **The sequence:** an ISS-style goal show of about 9.7 s, which any button skips after 1.5 s.
  - **GOAL! and the score:** big gold G-O-A-L letters drop in with a freeze and a shake; the score ticks up with the scorer's name, minute and badge; a second crowd roar.
  - **Celebration:** the camera follows the scorer into one of your approved celebrations, with team-mates running to him.
  - **Replay:** the last 2.4 s at 0.7× speed, with a REPLAY tag.
  - **Kick-off:** a fade, then back to kick-off.

**HUD:** restyled like ISS.
- **Top:** score and badges top-left, clock top-right.
- **Bottom band:** names, positions and stamina, with a radar in the middle. The band and radar fade when play is behind them.
- **Ratings:** shown only for your man, the man on the ball and the pass target.

**Stadium:** fully pixel-textured and checked from every corner.
- **Stands:** concrete steps, plastic seats in the club colour, brick side walls on every stand end, and corrugated roofs with steel trusses.
- **Around the pitch:** A-frame ad boards with crisp lettering, a big screen showing the score and GOAL, photographers behind the goals, club banners and waving flags.
- **Outside:** terraced streets, trees and a car park, with floodlight pylons outside the far corners. At night the ground is floodlit and the town is dark with lit windows.
- **Screenshots:** a 20-image tour is in `Saved/Screenshots/stadium3d_v100/`.

**Sprites:** a full audit of N01 and NK1 (`ArtWork/audit_v100/FINDINGS.md`).
- **The brown streak:** a stalk PixelLab drew out of the back of the head in the 60-degree run, walk and sprint, plus a blade above the keeper's head in his back-right view. Both are fixed.
- **Kit colours:** the socks and the keeper's sleeves now take the club colours; they stayed red and magenta before.
- **Repairs:** 76 frames repaired, and the worst 119 regenerated on PixelLab.

**27 bugs fixed**
- **Logic (16):**
  - the ball became untouchable after a "beats the keeper" shot came back off the woodwork;
  - AI carriers dribbled toward their own goal (own goals: 4 in 60 matches → 1 in 150);
  - the penalty keeper dived the right way even when beaten;
  - a goal in added time skipped half-time;
  - the pad's man ran off during restarts;
  - a crowded box emptied at corners and the keeper wandered off his line at penalties;
  - first-time passes were lost while the ball was in flight;
  - long throw-ins landed behind a man coming short;
  - a cross setting leaked into the next lob;
  - a sliding player could freeze holding the ball;
  - a stale parry flag on the next dive;
  - a slow set-piece bar;
  - broken sim counters (725 "passes") and three broken tests.
- **Visual (11):**
  - ratings over every head and over the cursor;
  - a ball shadow under a held ball;
  - the HUD and the big screen showing the new score before the goal card did;
  - GOAL letters covering the scorer;
  - unreadable radar dots;
  - the bottom band hiding players;
  - banner text overflowing its box;
  - the keeper's back-view blade still in the shipped atlas;
  - 720p HUD text running together;
  - off-screen team-mate arrows hidden under the HUD.

**Animation round 3** (gallery: https://claude.ai/artifact/CMzQ23KFd8y5fSMo3PnNYG)
- **390 takes to approve.**
  - **On the ball:** short pass, long pass, through ball, cross, corner, dribble.
  - **Defending:** jockey, block.
  - **Transitions:** getting up, stopping, turning.
  - **Keeper:** goal kick, walking with the ball, getting up after a dive.
  - **Count:** 25 takes each, plus 20 new slide tackles and keeper punts.
- **Cost:** about $15 on PixelLab this round (balance $335.86).

**Checks**
- **20-match sim:** 2.05 goals a match (150 matches: 2.16), 0 stuck. Goals are a little under the 2.3 target; that's balance (keepers save about 75% of the shots they dive at), not a bug.
- **Feel tests:** aimed passes 88-97%; through-ball runner gets it 78-81%; every set piece follows its arrow; throw-ins reach the ringed man 8 of 8.

## v0.9.9 (2026-11-28): the owner's picked animations, in 12 directions

**Your picks are in the game** (from the approval gallery, https://claude.ai/artifact/MUL6hBWZ4khtxFjWUaXH3M)
- **Outfield, one take each:** idle 04, walk 18, run 10, sprint 16, dribble 06, pass 16, shot 04, volley 13, chest control 00, standing tackle 13, fall 18, throw-in 15.
- **Header:** two Bests (02 and 16); each player always uses the same one.
- **Celebration:** no Best, so the seven you marked Yes are shared out among the players.
- **Keeper, one take each:** ready stance 08, chest catch 15, high catch 02, low gather 15, punch 02, throw 08, goal kick 04.
- **Keeper dives:** low dive 01; high dive has four Bests (00, 07, 08, 12), and a different one is picked per dive.
- **12 directions:** each take is drawn in 12 directions. The side you approved is your exact frames. The other six drawn sides are made from the same prompt and seed, starting from his frame turned to that side; the remaining five are mirror images. Cost $19 for 201 jobs (`Tools/pixellab/produce_approved.py`).
- **Dives** are drawn front-on as approved, mirrored for a dive to the other side, with his head clear the whole way. No more turned standing frame.
- **Timing unchanged:** each clip keeps the game's own timing, so the ball leaves at the same moment, with the take's contact frame lined up on it. Walk, run, sprint and dribble step by ground covered, as before. While a shot is charged, he holds the shot's wind-up.
- **Atlases:** N01 and NK1 now carry 12-direction art (`Tools/pipeline/build_anim_atlas.py`: palette snap, kit keys, drawn balls cut out). `-pfoldanims` shows the v0.9.8 poses.

**Still to pick**
- **Slide tackle and keeper punt:** all 20 of the first takes of each were No, so 20 new takes of each are at the top of the gallery. Until you pick, the old frames stay.

**Checks**
- **10-match sim:** 2.40 goals a match, none stuck. Gameplay timing is the same as v0.9.8.

## v0.9.8 (2026-11-27): passing power bar, true-direction passing, real through balls, a 3D stadium, and 490 animations to approve

**Animation approval round** (gallery: https://claude.ai/artifact/MUL6hBWZ4khtxFjWUaXH3M)
- 490 PixelLab animations for one player (N01) and his keeper (NK1), 20 or more takes for each of 25 actions. That includes 30 keeper dives (15 low, 15 high) and 20 goal kicks where the keeper steps back four paces and runs up. Each take is recorded as a GIF at game speed. The owner marks one Best per action, and the game's art is then built from those Bests in all 12 directions (`Tools/pixellab/produce_approved.py`).
- Made with `Tools/pixellab/anim_candidates.py` (text animation from the body's own frame; loops start and end on the same frame). Takes where the body changes size or hardly moves are re-rolled automatically. Drawn balls and stray pixels are cut out. `Tools/pixellab/rec_candidates.py` records the GIFs and builds the gallery. Cost about $21.
- Timings and frame counts follow a fresh ISS study by a Fable advisor (keeper dives: set, push, fly, impact, lie, kneel, with the head clear of the arms).

**Keeper catch frames: no more drawn ball**
- The ball PixelLab drew into the keeper's chest catch, gather, punch and punt frames is gone. Only the ball's pixels were redrawn (PixelLab inpainting), so his gloves and sleeves are untouched (`Tools/pixellab/debake_keeper_pixen.py`).

**12 directions**
- Sprites are now looked up in 24 slots of 15°, and each sprite set resolves a slot to the nearest direction it is drawn in. 8-direction art (today's) and 12-direction art (30° apart: south, a030, a060, east, a120, a150, north, then mirrors) both work, mixed per pose.
- Both bodies have clean 12-direction standing turns (`plclient.turns12`, PixelLab rotate). The animations are drawn in 12 directions once the owner approves them.

**Passing**
- **Power bar:** tap A for a short pass to the nearest team-mate the way you point. Hold it and a bar fills over the player (full in under half a second); the longer the hold, the further along the line the ball goes and the harder it's hit. The ball leaves on release, and a ring marks who it's going to.
- **True direction:** the ball goes where the stick points on screen. Being off the stick line now costs far more than lane openness can win back. If nobody is near the line, the ball goes into space along it, at the bar's distance.
- **Test results:** aimed passes reach the intended man 76-81% of the time (58-64% before), and tap versus hold finds the near or far man 12/12 each.

**Through balls, as in real football**
- Holding Y sends the runner off straight away, staying onside. Letting go plays the ball into the space ahead of him along the stick, and a longer hold plays it further ahead.
- The ball is weighted so he meets it in stride; his first touch carries him on. The keeper comes off his line to claim one he'll reach first. LB+Y lofts it over the line.
- **Test results:** the runner takes it in his stride 17 of 26 times (8 of 25 before). Still to improve: about a quarter are cut out when aimed into covered space.

**Goal kicks**
- The keeper steps back four paces and settles. X, Y or B runs him up for a long kick; A plays it short straight away.

**A 3D stadium**
- The ground around the pitch is now modelled in 3D and drawn through the game's own camera projection, so it lines up exactly and moves with the play.
- **What's in it:** advertising boards, a two-tier far stand with roof and floodlit lamps, a covered east end, an open west end seen from behind, and a low near stand with dugouts. Floodlight towers stand at the far corners.
- **Fans:** the 2D pixel fans sit on the seats facing the pitch, front views opposite the camera and back views on the near side. They stand up for goals.
- `-pfoldstadium` brings back the old painted backdrop.

**Checks**
- 10-match sim: 2.40 goals a match, none stuck. The new pass, through-ball and goal-kick tests (`-pfpasstest`) are in the feel test.

## v0.9.7 (2026-11-27): one new model and his keeper, every animation redrawn

**From the casting page to the pitch**
- The owner marked all 16 ISS-inspired stocky sprites (batch C) Yes. Each was turned in 8 directions on PixelLab ($1.27, `Tools/pixellab/idle_rotations.py`, `ArtWork/idle_rotations/`). C00 held up best from every side and became the one outfield model.
- **Same man in goal.** The keeper (NK1) is C00 in goalkeeper kit: long sleeves and grey gloves, same face and build (`Tools/pixellab/reset_bodies.py`).
- Both were recoloured into the template kit by PixelLab, so every club's kit still colours them in.

**Every animation, all 8 directions**
- 67 PixelLab jobs ($3.33, none failed). Outfield: run, sprint, walk, dribble, tackles and slides, passes and shots, volleys, headers, throw-ins, celebrations. Keeper: ready stance, shuffles, catches, punch, scoop, throws, punts, dives, running and walking.
- Five directions are drawn and the other three are their mirror images. Atlases: N01 has 487 cells, NK1 has 174.
- **Balls removed from the art.** PixelLab drew a ball into 30 outfield frames and 6 keeper frames. They're cut out by `Tools/pixellab/debake_ball.py`; the originals are kept under `_baked/`. The game draws its own ball.
- Every player on the pitch is now N01 and every keeper NK1. `-pfbody=mixed` brings back the five older bodies.

## v0.9.6 (2026-11-27): size back, closer camera, near/far post shooting, art reset started

**Players back to their old size, camera a touch closer**
- LARGE made the players far too big for the pitch. They are back to the v0.9.1-v0.9.4 size, and the PLAYER SIZE option is gone.
- Every camera setting is 15% closer than before.

**One model on the pitch**
- Everyone is drawn in one outfield body (B01) and one keeper body (BK2) until the new art is approved. `-pfbody=mixed` brings back the five bodies.

**Shooting: near post, far post, and the shot's quality decides it**
- Before, the shot followed the stick's line to the goal line, so running at goal from the side always went near post.
- Now the stick picks the post: pushed up or down the screen, that post; toward goal or let go, the far post.
- The shot's quality comes from timing (B held about a third of a second is clean; a tap is weak; held to the end is snatched), the shooter, distance, angle, a defender close by, and sprinting.
  - **Bad:** at the keeper, or dragged wide. Never beats him.
  - **Good:** toward the corner, the better the closer. The keeper dives and saves it or doesn't (beaten 20-60% of the time, less by a good keeper).
  - **Amazing:** into the top of the corner at full pace; beats the keeper nine times in ten.
- New `PFPLACE` test (54 pad shots against a keeper): near post 14, far post 40; bad 0 goals of 8, good 9 of 39, amazing 6 of 7.

**Art reset: south idle casting**
- 112 south idle candidates from PixelLab ($0.58), one kit, all 64×64 and styled from the owner's R08 south idle pack: relaxed, A-pose, T-pose, stockier, ready stance (`Tools/pixellab/idle_candidates.py`, `ArtWork/idle_candidates/`).
- They are on an approval page for Yes / No / Best. The approved one becomes the single model: 8 directions, then each animation, checked before it goes in.

**Tests:** 20-match sim 2.30 goals a match, 0 stuck.

## v0.9.5 (2026-11-27): studied from ISS Deluxe, frame by frame

The owner sent an ISS Deluxe study pack (61 stills, three gameplay videos). The keepers, the players' size and build, the shots, the ball and the flow of play were all measured frame by frame (`docs/ISS_STUDY.md` section 8). Nothing from it is copied: only timings, proportions and behaviour.

**Players no longer look thin**
- **Why they did.** An ISS player stands about 3.5 pitch-metres tall (2× real), ours 1.07 m. Our bodies were also built "tall and slender": the head about 1/8 of the height (ISS 1/5) and 3-4 px legs (ISS about 5 px).
- **New stocky bodies, every pose redrawn with PixelLab.**
  - All 5 outfield bodies and both keepers.
  - Each standing turn was widened 1.3× with a 1.25× head at the same height, then cleaned up. Every animation was regenerated from those turns on fresh skeletons: run, sprint, dribble, tackle, slide, kicks, celebrations, throw-ins and all the keeper's sets.
  - That is 282 jobs, $6.16.
  - The keepers' flat dive frames are thickened to match.
  - Four frames with a ball baked into the art were redone, so the ball no longer appears twice.
- **PLAYER SIZE option:**
  - **LARGE (1.2×, the new default)**: sprite pixels exactly 2:1 at the WIDE camera, the closest to ISS.
  - MEDIUM (0.9×).
  - SMALL (0.6×, the v0.9.4 size).
  - The A/B captures are in `ArtWork/ab_v095/`.

**Goalkeepers, as ISS does them**
- **One long-held stretch in the air:** a low dive flies 0.29 s, a top-corner dive 0.45 s (ISS 0.28 s and 0.47 s).
- **Dives to where the ball will be.** Every dive used to cover his full reach, which carried his hands a metre past a ball heading 2.6 m away.
- **Timed to meet the ball:** he leaves the ground at most 0.45 s before it arrives (ISS 0.23-0.35 s).
- **Down and up:** he lies about 0.4 s, then kneels and gets up (he used to snap straight back to his feet).
- **Safe hands:** a ball he gets to is held 60-95% of the time (was 45-95%). ISS held 6 of 6.
- **After a standing catch or pick-up he goes down on the ball** for a moment, as ISS keepers always do.
- **BK1's dives were black for every club** (its source kit was black, so it never took the club colours). It now dives in the club's kit.
- Corner-shot test (PFSAVE, 18 shots): 7 goals and 9 caught before, now 2 goals and 13 caught.

**The ball**
- **Heavier flight:** gravity is 13 m/s². ISS's ball falls at about 16 m/s², real is 9.81. Lofted balls, crosses and shots now come down with weight.
- **Deader bounces:** a bounce keeps 74% of the ball's pace (was 86%; ISS 69%).
- **Landing cross:** a small cross on the grass marks where a high ball will come down, until it lands (ISS).

**Balance:**
- 40-match sim: 2.22 goals/match, 17.7 shots, 0 stuck.
- Through balls: the pad's side completes 71%, the AI 75%.
- Career test passes.

**Known:**
- The new art keeps every pose the game draws. The older arcade run cycles (`runa`/`runb`) aren't regenerated: the game draws the v0.9.2 realistic cycles first, so nothing visible is lost.

## v0.9.4 (2026-11-27): through balls that go somewhere

**Through balls (Y), rebuilt**
- **Played into space, 14-30 m beyond the runner.** The passer tries 25 spots ahead of the run (five lengths, five angles) and follows the ball's path against every defender: when each one can read it, turn and get there, and when the runner can. He picks the longest lead the runner still wins. The spots stay inside the pitch and short of where the keeper just walks out for it.
- **Over the top when the ground lane is shut:** a lofted through ball that lands short of the space with backspin, checks up and sits up for the runner.
- **Weighted for the runner:** the pace is set so the ball reaches the space as he does, still rolling. A poor passer gets the weight wrong (about ±10% at 20, ±1% at 90).
- **Runner burst:** the intended runner gets a burst while the ball travels, +10% (a plodder) to +30% (a flyer) on top speed and twice that on acceleration, scaled by Pace, Acceleration and Reactions and capped at 13.5 m/s. He sprints onto the ball where it has slowed into his stride, for the pad's side and the AI alike. Turf kicks up behind him.
- **Defenders have to turn:** a back line can't sprint until it has read the ball and turned (reactions + 0.3 s), it gets a body to the ball rather than a stretch, and a runner level with a defender in the race wins it.
- **LB called runs are timed:** he bends along the offside line until the pass, then goes.
- **The AI plays through balls too** (it only ever played short passes and lobs before).
- **HUD:** a fading ring marks where your through ball is going, and a yellow ring marks who LB sent on a run.
- **Numbers** (new `-pffeeltest` PFTHRU test: a midfielder at or behind halfway, both sides in shape, 24 balls each). Before: 9 m average, the runner 2-3 m from where it stopped, longest 23 m. Now: the pad's side completes 15/24 (62%), averaging 33 m (longest 46 m); the AI completes 16/24 (67%), averaging 34 m (longest 53 m). Bursts average x1.23. In a 7-minute autopad playtest, 16 of 23 were completed (70%), averaging 23 m.

**Fixes and improvements (24)**
1. **Diving keepers had their hands in the wrong place.** The body travelled along the dive and his full reach was added again on top, so shots 0.3-0.5 m from a diving keeper went in. Corner-shot test: 12/18 goals before, 7/18 now (39%, about the real rate from 17 m).
2. **Halves no longer end mid-attack.** The whistle used to go whenever the ball was loose, including with a shot in the air. It now waits for play to leave the final third (8 s at most).
3. **Your free kicks:** B shoots (aimed with the stick, like open play), A passes, X crosses into the box. Before, any button near goal was an automatic shot.
4. **Your goal kicks:** A plays it short to the man the stick picks; anything else launches it where the stick points (it was always a random long ball).
5. **Your corners:** stick across the box = far post, any other way = near post, no stick = the middle, A = short to the edge of the box.
6. **Keeper crowded fixed:** your player leaves the area at a run, by the nearest edge, when their keeper holds it. Playtest "keeper crowded ticks": 63 before, 0 now.
7. **AI passing reads the lane:** longer balls need a wider lane, and a ground pass into a shut lane is held unless he's under pressure. Completion holds at 67% (was 68%) even though the AI now also plays through balls. The ~80% real-world figure is still open.
8. Called runs and bursts are cleared at every restart (a called run used to carry on through a throw-in).
9. **The playtest bot shoots** (0 shots in a match before, about 12 now) and plays LB + Y through balls. The PFPLAY log now counts through balls.
10. **Result screen:** presses are ignored for the first second (a pass at the whistle used to skip it), each side's scorers are in their own column (a 3-3 showed only four events), and possession reads 50-50 before a ball is kicked (it read 0-100).
11. **Friendly menu:** HALF LENGTH is saved (only the Options screen saved it), HOME and AWAY can't be the same club, and B backs out of the pre-match screen.
12. The title screen shows the real version (it said v0.1.0).
13. The manage view no longer floats 22 player ratings over the dots pitch.
14. Team OVR beside the clock counts only the players still on the pitch.
15. No control ring drawn under a sent-off player.
16. No log warnings for officials' and managers' missing hand anchors (they never hold the ball).
17. **Career:** your result appears in the news and, after INSTANT RESULT, in a message (it was only in FIXTURES).
18. **Career:** NEW CAREER asks before overwriting a save, and CONTINUE says so when a save can't be loaded (it did nothing).
19. **Career:** you can't release or sell below 16 players or 2 keepers (an empty XI was possible).
20. **Career:** ACCEPT BEST OFFER needs an open window and a buyer who can still pay, and stale bids lapse when the window shuts.
21. **Career:** offers no longer overlap the player-card menu, and the Prospects title no longer shows an old message ("Career saved.").
22. **Career:** a player who changes club mid-season gets a free shirt number and is no longer "dropped" at his new club.
23. **Career:** STAY on the Offers screen says you stay (it showed "NEW MANAGER ... TAKES CHARGE"), and fees and wages in bid notes are formatted as money.
24. **Tests:** the sim's "shots wide/over" no longer counts passes intercepted in the air, and the feel test's dribble check measures again (it read 0.00 m).

**Balance:** 20-match sim 2.40 goals/match, 0 stuck (2.20 before). Career test: 2 seasons, divisions intact, save and load round trip OK.
**Known:** AI pass completion is 67% (real ~80%). The dark green specks on some night stadium art remain (left for the 3D stadium work).

## v0.9.3 (2026-11-27): aim where you point

- **Shots go where the stick points:** the ball is aimed where the stick's line meets the goal line (near post, far post, anywhere between), kept just inside the posts; no stick aims at the far corner. The pad's random shot error is under half what it was, scaled by the shooter's rating. Aim test: 9 shots from three spots all land within about a metre of the target (75-rated shooter).
- **Passes go where the stick points:** the target is picked by the angle on screen, as the controller sees it, inside about 37 degrees, before anything else.
- **True 8-way movement:** the controlled player faces and runs along the chosen direction at once (no curving through a turn); reversing still costs speed.
- **Keepers dive:** only a ball straight at him (under 0.45 m away) is caught standing; anything wider is a dive, and the passive body block only fires on a ball that hits him. Save test: 18 corner shots, he dived at all 18 (caught 4).
- Balance: 20-match sim 2.20 goals/match (dives 3.4 per match, standing saves 1.5), 0 stuck.

## v0.9.2 (2026-11-27): realism, ratings and called runs

**Movement and animation**
- Realistic 12-frame run, sprint and dribble cycles for all five outfield bodies (PixelLab, $1.51 + B01's two takes), gait-data angles instead of v0.9's exaggerated set. `-pfarcade` brings the arcade cycles back.
- Players 40% smaller against the pitch (v0.9.1), game speed 1.05 (was 0.85).
- Idle players stand calmly: they settle on their spot and stay there, the breathing frame shows briefly every few seconds, and the drawn view only changes once the facing is clearly in the next direction.

**Play**
- Keepers time their dives: only at real shots, they shuffle across while the ball travels and leave the ground just in time to arrive with it.
- **LB with the ball** sends the best-placed team-mate on a forward run; **Y** plays the through ball into his path. Through balls go further (10 m + ahead of the run) and die into the space.
- A much wider gap between bad and great players (speed 3.0–9.9 m/s, touch, passing, shooting, reactions, tackling), a ±12 spread inside each squad, and poor passers misplace some assisted passes.
- Ball physics closer to real turf: gentler rolling deceleration, livelier bounce.

**Ratings on screen:** each player's rating over his head (red under 55, amber to 69, green 70+), on the name bars, and both teams' ratings beside the clock.

**Camera:** WIDE is the default (owner's pick).

**Stadium fixes**
- The camera no longer scrolls over the bare concrete below the near touchline.
- The high-detail grass only paints where the stadium art is grass (no more green over the track, boards and stand bases).
- Sunset no longer turns the pitch mustard.
- Known: some stadium art has dark green specks on the track at night; left for the 3D stadium work.

**Tests:** 30-minute recorded autopad session (6 matches, 20 clips), no errors; 20-match sim 1.95 goals/match, 0 stuck.

## v0.9.0 (2026-11-26): the feel pass

The owner rated v0.8.1 "2 or 3 out of 10". This round goes after the reasons, measured against the ISS Deluxe study.

**Scale and camera**
- Players are drawn at true size against the pitch (they were half size), and the camera pulls back to match. Sprites are as big on screen as before, but you see about 28 m of pitch instead of 14 m. The pitch is half as many screens long, and speeds match ISS for a player's height. `-pfscale=0.5` is the v0.8 framing.
- Six camera zooms in Options (CLOSEST, CLOSER, STANDARD, WIDE, WIDER, WIDEST). Comparison shots: `ArtWork/camera_v09/compare_A.png` and `compare_B.png`. `-pfcam=0..5` picks one; `-pfcamsweep` captures all six.

**Play**
- **Locked passes.** Once you pass, the receiver ignores the stick and runs onto the ball himself until he has it (lofted balls: to where they come down). A pass or shot pressed just before it arrives is still played first time.
- **Taking a man on.** You dribble at 93% of running speed (was 80%). Defenders jockey instead of sprinting into you. A tackle from behind, or on a man shielding the ball, usually fails, and a missed tackle leaves the defender beaten for a moment. A loose touch can no longer be nicked almost at once (it was 5% per 120 Hz step).
- **Movement weight.** An about-turn costs speed and takes about 0.1 s through the in-between directions (it was a one-frame flip).
- **Shooting.** 23–38 m/s at full power (was 17–33), a firm tap, quicker charge, and a freeze-frame and camera kick when you strike it.
- **Passing.** ~22 m/s (ISS), up from 12–16.5.

**Animation (PixelLab, all seven bodies)**
- Slide tackle: drop, a flat slide with the leg out (held 0.38 s), hand down, crouch up, with turf and dust thrown up behind.
- Shot: big back-swing, high follow-through. Tackle: lunge and poke.
- Run, sprint and dribble: harder lean, high back heel, bigger arm drive; the dribble is bent over the ball.
- Keeper dive: crouch, thrown take-off, reach, then the owner's flat R08 flight and landing, with turf where he lands; no get-up, he snaps to ready (ISS).

**Crowd**
- The owner's 20 supporters got a 3-frame cheer and a 3-frame "no!" (PixelLab). On a goal the scorers' fans cheer and the others put their hands on their heads; a save or the woodwork makes the shooting side's fans clutch their heads.

**Bug fixes**
- Kit clash: striped kits against reversed stripes (Northcalder v Saltmarsh) no longer clash; 1.2% of pairings that clashed with both away kits get a plain change kit.
- Fans were drawn twice too big once players went true size.
- Dust uses its own random numbers, so `-pfsimtest` results stay comparable.
- The playtest bot carries the ball in when free (it passed every 2.2 s and almost never shot).

**Tests:** 20-match sim 1.55 goals/match, 0 stuck; pad side 84% passes completed in an autopad match; feel test reverse 0.11 s, passes answer every press.

**Cost:** about $16 on PixelLab across the round (fans $3.95, animations ~$8.5 of our jobs; the rest of the balance drop was the medieval project running at the same time).

## v0.8.1 (2026-11-25): base bodies are the default

The art plan from v0.8's status report, now in the game. Every player is drawn in one of seven hand-checked base bodies, and the sprite material colours in his club's kit (stripes, hoops and halves included). Each body has one consistent animation set, so runs, sprints and dribbles cycle properly in every direction.

- **Seven bodies.** Five outfield bodies with different builds, skin tones and hair, and two keepers. All come from the owner's own south idles and the v0.6 template bodies.
  - Each outfield body has 273 frames in 5 drawn directions (3 mirrored): run 8, sprint 6, dribble 6, walk 4, slide 4, tackles, falls, passes, shots, volley, headers, chest, celebrations and throw-in.
  - The keepers have their set position, shuffles, catches, scoop, punch, throw, punt, dive starts, run and walk, plus the owner's six audited flat dives from the R08 pack.
- **Each player keeps his look.** His template body maps to the nearest base body by skin tone and hair, so a squad looks the same match to match.
- **Generated the v0.8 way:** one PixelLab job per animation, frames in playing order, natural gait angles, three takes, with the cleanest take picked per direction and animation. Every direction was audited by eye.
- **Better clean-up** (`Tools/pipeline/build_base_atlas.py`):
  - Grey and purple leftovers inside a kit area become that kit.
  - Pinned takes (`ArtWork/base_pilot/picks.json`) replace one with a ball stuck to the boot.
  - A sash that one body's back views grew, which isn't in its front design, is painted out.
- **Held back: B06** (ginger mop). Its hair is a different colour in the front view than in the others, and its standing turns have a hair wisp the moving frames don't have. Those players use B02, the other golden-tan body.
- **`-pfclubsets`** brings back v0.7's per-club kit art. Those 279 sets stay in the build for now.
- **Cost:** $27.40 of PixelLab credit for all bodies, pilot included.

## v0.8.0 (2026-11-25): assisted passing, real slide tackles, proper goals, ISS run cadence, the ball in the keeper's hands

From the owner's notes on v0.7.0. Timings come from a frame-by-frame study of the owner's ISS Deluxe reference video (`docs/ISS_STUDY.md`). We match the feel and craft with Proper Football's own art; nothing from that game is copied.

### Passing (owner: "doesn't feel good at all")
- **A always finds a team-mate.** If nobody stands in the stick's direction it widens the search, then takes the nearest man, instead of kicking the ball into empty grass (most of v0.7's lost passes).
- **Assisted, predetermined passes.** A short pass (A) picks the team-mate, aims where he'll be when the ball arrives, and travels at a steady, snappy speed (12 to 16.5 m/s) with no slow roll-in. It is steered onto his feet in flight and killed dead there.
  - A pass from your side is never misplaced.
  - AI passers keep about a third of their usual error.
  - The ball turns loose the moment it is touched, deflected or lifted, or if the receiver runs away from it.
- **The receiver checks his run** and steps toward the ball instead of chasing its path. The one you control does this when your stick is idle.
- Through balls (Y), crosses and lofted passes (X) are unchanged: they still go into space.

### Slide tackles (owner: "don't work, no animation")
- **They work.** Your slides: with the ball within 5 m, a slide locks onto where it will be, and the boots reach a little further. A side-on slide that catches the man after the ball is a foul less often. From behind it is still almost always a foul. AI slides keep v0.7's contact rules (the generous version halved the goals in AI matches).
- **They show.** Slides are drawn side-on, as the front and back views read as a man standing with his arms out. They go slide, then sitting on the turf with the leg out, then up: 0.73 s in all, about 2 m, as in the ISS study.

### Goals (owner: "ruined, terrible")
- **New goals drawn in code, pixel-art style,** in the same projection as the ball and players, so posts, bar and net always agree with the physics:
  - True proportions: 7.32 m wide, posts 2.44 m at the players' half height.
  - White posts with a grey shade, and a see-through mesh net 2 m deep with grey back stanchions.
  - The frame casts a shadow, and the net bellies out when a goal goes in.
- The v0.7 photo goal had been squashed to half height as if flat, which threw the back of the net into the wrong place. `-pfgoalart` still draws it, for comparison.

### Running and dribbling (owner: "legs move far too much", "runs look abysmal")
- **Cadence from the ISS study.** Speed comes from longer strides, not faster legs:
  - 1.5 to 1.9 steps-pairs per second (was about 4); the dribble uses the same cycle, a touch slower.
  - The speed of play is unchanged.
  - `-pfcada=` / `-pfcadb=` tune it.

### Goalkeepers (owner: "the ball isn't held properly", "dives need to be proper")
- **The ball is always in his hands.** Every ball-in-hands frame of every keeper (and every throw-in) has a measured hand point (`Tools/pipeline/hand_anchors.py`, 279 sets). The held ball is drawn there, in front of him, or behind him when he faces away. Before, it hovered at a fixed height that didn't match the half-size bodies.
- **ISS-style dives.** A quick lunge, then a short flat flight on an arc (0.22 s, higher for a high dive). He lands full length on the turf for about half a second, then he's up. A caught ball stays in his gloves throughout.

### Sprites (owner: "pixel bleed, missing pixels, grey spots")
- **Most of the damage was our own clean-up.**
  - v0.7's "mannequin ghost" rule erased real grey and navy kit.
  - Its baked-ball rule punched holes in white shirts and socks, then deleted the boots and hands it had cut off.
- **Both rules are now careful** (`Tools/pipeline/build_club_atlas.py`):
  - Detached hands and feet are kept; specks, balls, grey crumbs and stray fragments are dropped.
  - 1–2 px holes are filled, alpha is hard, and every cell keeps a 2-pixel margin so the sprite material can't bleed into its neighbour.
  - White and light kit is tone-matched to the owner's south idle before the palette snap, so it no longer turns grey.
  - The owner's south idles are untouched (byte-identical).
- **Sprites are drawn at whole-pixel positions.**
- **All 279 sets rebuilt.** Audit (`Tools/pipeline/audit_sprites.py`, `ArtWork/audit_v08/`):
  - Pinholes 29,905 → 687 (those left are in the owner's own idles and pack dives).
  - Cells touching their edge 1,264 → 0.
  - Stray balls 344 → 76 (mostly raised gloves).
  - Grey patches cut back to the level of genuine grey kit.
- **The airplane celebration frames** (66 broken cells) are no longer used.

### Testing
- **Playtest** (`-pfautopad`, 16 minutes, 45 screenshots, then re-tests; log in `docs/STATUS_v0.8.md`): the auto-player's short passes went from 36% to **85% completed**, 75 of 94 to the intended man.
- **Balance** (60 AI matches): 1.7 goals, 15.9 shots and 63% of passes completed per match (v0.7: 2.1, 16 and 65%).
- **`-pfactshots=N`:** screenshots of keepers holding the ball, keepers landing after a dive, and slides.
- **`-pfoldhold` / `-pfgoalart`:** draw the v0.7 held ball or goal, for comparison.
- **New counters:** `PFPASSLOST` logs every lost pass of yours, and `PFPLAY` lines now count short passes.
- `Tools/pipeline/audit_sprites.py` audits every atlas cell, `hand_anchors.py` measures the hand points, and `contact.py` tiles screenshots.

### Known issues
- **Run art:** individual run frames still vary from club to club, because each club's set was generated separately. Fixing that needs the base-body plan in `docs/STATUS_v0.8.md`, which needs the owner's OK to spend.
- **Weak sets:** `rochdale_home` and `derby-county_home` have the most broken frames.
- **Stadium near side:** still empty, as delivered.

## v0.7.0 (2026-11-25): every club in its own kit, the Laws of the Game, your stadiums, fans and goals

From the owner's notes on v0.6.0 and on the v0.7 work in progress.

### Players
- **Every club plays in its own kit.** Each club gets one player in its home kit, one in its away kit and its keeper, generated from the owner's south idles. The poses are new and exaggerated, ISS-style: high knees, big arm pumps, huge backswings and follow-throughs (`Tools/pixellab/poses_x.py`, `produce_clubs.py`). Clubs without a set yet use the shared bodies.
- **Same art in every direction.** Every frame uses only the colours of the owner's south idle for that player. The idle's speckled grain is added back until each frame's texture measures the same (`Tools/pipeline/build_club_atlas.py`).
- **Bugs fixed:**
  - Grey ghost legs left over from the pose generator ("players standing in their legs").
  - Footballs drawn into frames.
  - Big hairstyles turned into a block floating above the head; those players are no longer used as animated bodies.
- **Keeper dives fly flat.** They use the six dive and smother frames that passed a strict audit of the owner's R08 action pack, in each club's keeper kit. The pack's outfield actions failed the audit (scrambled legs) and are not used.

### Rules (docs/RULES.md)
- **Keepers:**
  - A keeper handles the ball only inside his own area.
  - Nobody may challenge a keeper holding the ball. Opponents run out of the area, the one you control included.
  - Holding it for more than 8 seconds gives the other side a corner.
  - The back-pass rule applies.
- **Offside:** given when the ball is played, flagged by the assistant on that half.
- **Restarts:** opponents stand 9.15 m from free kicks and corners and 2 m from throw-ins, and defenders form walls. Goal kicks are kicked off the ground.
- **Cards:** a second yellow is a red, and denying a clear goal-scoring chance is a straight red.
- **Goals that don't count:** straight from a throw-in, or straight from an indirect free kick.

### Controls (owner's layout)
- **Buttons:** A short pass, B shoot (hold for power), X cross, Y through ball, LB + B chip.
- **Right-stick skill moves:** flick left for a feint, flick right for a step-over that knocks the ball right. Nearby defenders may commit the wrong way.
- **Aftertouch curl:** push the stick across a shot, cross or chip just after striking it to bend it.
- **Your keeper:** you control him when he has the ball. In his hands he can carry it inside his area, and throws, rolls or kicks it out of his hands.
- **Throw-ins:** rings mark your three nearest team-mates. Point at one, then press A.
- **Off-screen arrows:** while your side has the ball, arrows at the screen edge point to team-mates you can't see.

### Ball and passing
- **The ball stops.** It now has real rolling friction, so a loose ball never rolls for long. In the playtest the longest roll was 4.7 s.
- **Passes arrive.** They're weighted to reach the receiver still rolling, aimed just ahead of him, and he runs onto the ball's path. The receiver you control does this when your stick is idle. A pass can't be cut out in its first 2.2 m. AI pass completion went from 28% to 65%.
- **Goals stay in.** The ball stays in the net, and the net bulges back and springs into shape.

### Stadium
- **Your stadium images,** shown exactly as provided. Only the pitch is redrawn.
- **Your supporters** sit in every ground's own seats, at the players' scale, in the home club's colours, and stand up for goals. They never stand on the track or by the advertising boards.
- **Your goals:** the pack's goal art, at half height to match the players. The posts stand about 1.3 player heights, as in real life.
- **Grass with depth and light:**
  - The far stand's shadow, long and cool at sunset.
  - Brighter pools toward the floodlights.
  - Worn goalmouths and centre spot, and grass blades that catch the light differently on each stripe.
  - The centre and penalty spots are now real size.

### Balance (headless AI matches)
- 2.1 goals and 16 shots per match, with 65% of passes completed (v0.6: 4.0 goals and 26 shots).

### Testing
- **`-pfautopad`:** an auto-player plays your side through the real controls, match after match, logging pass completion, roll times and keeper crowding. A 30-minute run with 90 screenshots found the low pass completion, the slow exit from the keeper's area and the oversized spots, all fixed above.
- **`-pfhome=` / `-pfaway=` / `-pfstage=`:** pick the clubs and the kick-off time.
- **`-pfcamx=` / `-pfcamy=`:** hold the camera on a point.
- **`-pfdiveshots=N`:** screenshot keeper dives.

### Known issues
- The near side of the stadium images is empty, with stray wall panels, as delivered.
- Throw-ins are rare in AI play: the AI seldom puts the ball out.
- Second-choice keeper kits use the shared keeper bodies.

## v0.6.0 (2026-11-24): passing fixed, ball at the feet, ISS Deluxe pace and pitch

From the owner's playtest of v0.5.0: passing was unresponsive, the dribble ran too far from the feet, turns needed to be quicker, the game must be single player and offline only, and the look and flow should follow ISS Deluxe as closely as possible, studied frame by frame from real footage.

### Fixes
- **Passing was unresponsive.** The match runs at a fixed 120 Hz, and a button press only counted on the frame it happened. Above 120 fps (full screen) many frames run no match step, so most presses were thrown away. Presses are now carried to the next step and buffered for 0.22 s. A press during a turn or trap still counts. The ball leaves the boot on the press, and the clip just plays out. A pass pressed as a teammate's ball arrives plays a first-time pass instead of switching player. The feel test measures it: 20 of 20 single-frame presses at 300 fps passed, with the ball away within 0.01 s.
- **The dribble ran too far ahead.** It was tuned in metres for full-size players, then players were drawn at half height. The ball is now touched every step and stays 0.24 to 0.40 m ahead (0.26 to 0.44 of a player's drawn height), the same range as in the footage. It swings round with the body at once on a turn.
- **Turns.** The controlled player faces the new direction at once and keeps most of his speed through a cut (72 to 97%, by agility). AI players keep their v0.5 turning so match balance is unchanged.
- **Single player, offline only.** There was no online or multiplayer code; friendlies were already HOME, AWAY or WATCH with one human. The engine's online subsystem plugins are now disabled in the project too.

### ISS Deluxe look and flow (see docs/ISS_STUDY.md)
- **Pace.** Measured from the footage, ISS players run about 5 to 6 of their own heights per second and passes travel about 12. With the half-size players, ours ran about 6.8 and 18. A global `GameSpeed` of 0.85 brings them to about 5.8 and 15. Halves keep their real-time length.
- **Run cycle.** Stride length is scaled to the half-size bodies, so a two-step cycle takes about 0.3 s at a jog, as in the footage (0.27 s).
- **Pitch.** Narrow diagonal mowing bands (0.5 m, about 0.4 of a player's height) in the grass colours sampled from the footage, a bright yellow-green, over the same dithered speckle.

### Balance
- AI matches: 4.0 goals and 26 shots per match (v0.5: 5.3 and 35).

## v0.5.0 (2026-11-24): ISS framing, dithered pitch, hard shadows

From the owner's reference shots of ISS Deluxe: the camera needed to be much closer, and the pitch needed the same dither, shadows and contrast.

### Changes
- **Camera much closer.** NEAR, the new default, shows about 14 m of pitch across at 1080p, and every sprite pixel is exactly 2×2 screen pixels, so players are crisp and big on screen (about 128 px tall at 1080p). Players stay at the half size relative to the pitch that v0.4 set. MEDIUM is 1.5:1 and FAR is 1:1 (about 28 m across). Saved camera choices from earlier versions are reset to NEAR.
- **Dithered ISS-style pitch.** A new pitch material (`M_PFPitch`, made by `Tools/ue/make_assets.py`) draws the grass in pixels the same size as the sprites' pixels. It uses clustered dark and light speckle over high-contrast mowing stripes, with white markings to real dimensions. The pattern is locked to the world, so it doesn't swim when the camera pans. Sunset and floodlit tints come from `Tools/pipeline/pitch.py`. It replaces v0.4's smooth pitch image, which has been removed.
- **Hard shadows.** Player and ball shadows are darker, hard-edged and cast toward the lower right, like ISS.
- Goal net strands are one art pixel wide, so they match the pixel scale.

### Known issues
- At this zoom the stands and the sand behind the goals (still the plates' upscaled art) look very blocky when they're on screen.
- Lying, diving and other horizontal keeper poses still use stand-ins.

## v0.4.0 (2026-11-24): half-size players, HD pitch and goals

From the owner's playtest of v0.3.0: the players were still too big, the cameramen and coaches were too big and stood in the stands, and the pitch looked low resolution.

### Changes
- **Players at half size.** Everything with height is drawn at half the stadium projection's height scale (`FPFMatch::HeightScale = 0.5`): players, officials, coaches, crew, shadows, the ball's flight and the goals. They stay consistent with each other; a header still meets the ball at head height. A 1.8 m player is now about 20 stadium pixels tall (about 50 screen pixels at 1080p on the default camera). Gameplay distances are unchanged.
- **Smooth sprites below 1:1.** The sprite material now takes 3×3 samples per screen pixel after the kit recolour, so half-size pixel art is smoothed instead of dropping rows.
- **New HD pitch.** The stadium plates' grass was 1280×720 art upscaled 3×. A new ground-space pitch is drawn over it, made by `Tools/pipeline/pitch.py` at 32 px per metre: ISS-style mowing stripes across the pitch (20 between the goal lines), fine grass grain and crisp anti-aliased markings to real dimensions. It is tinted per lighting stage (daylight, sunset, floodlit) from the plates' own grass.
- **Goals drawn in code.** Posts, crossbar, net mesh, rear frame and ground shadow are drawn in screen space at full resolution and at the same height scale. The posts and crossbar are depth-sorted with the players.
- **Crew and coaches off the stands.** The far touchline backs straight onto the stand, so nothing stands there now. The coaches stand in technical areas on the near-side track, and the cameramen stand behind each goal and on the near track. The far-side assistant referee runs just inside the far touchline.

### Known issues
- Lying, diving and other horizontal keeper poses still use stand-ins.
- The stands and the sand behind the goals are still the plates' upscaled pixel art.

## v0.3.0 (2026-11-24): art gaps closed, kit polish, feel test

### Changes
- **Every body complete.** The missing 15-pose batch for body O29 was regenerated (PixelLab static poses), so all 32 outfield bodies have every pose in all 8 directions.
- **No more green specks.** Blended template-green pixels at the shorts' edges used to keep their raw green in every kit. They are now part of the shorts and take the club's colour. All 45 atlases were rebuilt.
- **More build-up play.** AI players pass more in midfield and under pressure, instead of running at goal. AI matches average about 5.3 goals.

### Tooling
- **`-pffeeltest`:** a headless control test. It drives the human player with a scripted stick on an empty pitch and times top speed, reversal, facing and stopping, with and without the ball, for a slow and a fast player. Today's numbers:

  | | Slow player | Fast player |
  |---|---|---|
  | Top speed | 4.5 m/s in 0.28 s | 8.6 m/s in 0.23 s |
  | Reversing direction | moving back in one 120 Hz tick, facing back in 0.11 s | moving back in one tick, facing back in 0.07 s |
  | Stop | 0.15 s | 0.28 s |

- **`-pfsimtest`** now also reports passes, blocks, keeper dives and saves, and how each goal was scored.

### Known issues
- Lying, diving and other horizontal keeper poses still use stand-ins. They need a different generation method, planned next.
- Sprite pixels are drawn at true size, so at 1080p they are not an exact multiple of screen pixels.

## v0.2.0 (2026-11-24): true scale, arcade feel

From the owner's first playtest: the players were too big for the pitch, turning slid, everything felt draggy, dribbling feet ran like a rabbit's, and the camera was too far out. Also: no button worked in v0.1.0.

### Fixes
- **No input in v0.1.0.** The input settings were in the wrong config file, so the packaged game ran on the old input system and ignored every key and button. `Config/DefaultInput.ini` now carries them. The controller also forces Enhanced Input itself and reads keys and pad buttons directly as a backstop.

### Changes
- **Players at true size.** A player is drawn 1.82 m tall in the stadium's own projection, so players and pitch share one scale. Before, they were about 1.6 times too big.
- **Camera closer.** About 35 m of pitch across (was about 40 m), close to the owner's kick-off reference framing. Options now has **CAMERA: NEAR / MEDIUM / FAR**.
- **Arcade movement:**
  - The player goes where the stick points at once. No more drifting sideways through a turn.
  - Pad and keys move in 8 screen directions, matching the 8-direction sprites.
  - Top speed comes in 0.17 to 0.6 s depending on acceleration (was up to about 2 s).
  - A full about-turn takes 0.06 to 0.16 s depending on agility.
  - Agility now decides how much speed survives a sharp cut.
  - Players stop in about a quarter of a second.
- **Snappier actions.** Passes and shots make contact sooner. Players keep most of their speed while passing. The slowest animation rate went from 0.72x to 0.95x.
- **Cleaner running.** The run cycle runs on a smooth timer with a realistic stride length (longer strides when faster), so frames never skip and feet never blur. The sprint pose shows only while actually sprinting, so it no longer flickers.
- **Scripted dribbling.**
  - The ball is touched on the run cycle's foot-contact frames, rolls out, and comes back to the next contact.
  - Good close control touches it every step; heavy-touch players and sprinters touch it every other step and further ahead.
  - A sharp cut at speed can lose a poorly controlled ball.
  - Defenders can nick a heavy touch.
- **Match AI rebalanced for the new feel:**
  - Defenders tackle as soon as they are in reach (after their reaction time) and keep the ball when they win it.
  - Back-line players mark the nearest attacker goal-side in their own half.
  - Shots can be blocked.
  - Keepers close down a dribbler and smother at his feet.
  - AI attackers shoot from close in rather than walking the ball in, and change direction at a human rate.
  - Headless test: 5.5 goals and 37 shots per AI match, no stuck restarts.

### Bug fixes
- Sent-off players came back on: they could take kick-offs, receive passes, win headers and be switched to. They now stay off.
- The second half was kicked off by the wrong team after certain goals.
- A restart with no available taker could hang the match.
- Keepers holding the ball on their line could carry it over it and concede.
- Career: your cup ties were simulated instead of played when they fell on a league matchday. You now play both.
- Career: quitting a match mid-game kept the score at that moment. The rest of the match is now simulated.
- Career: several bids at once could take the transfer budget negative. Pending bids now count, deals re-check the money, and AI buyers pay for your players.
- Career: the fixtures list coloured the wrong results.
- Career: after a sacking, your old club's contracts and results were still treated as yours.
- Career: youth-match kids were matched by name, so a same-named adult could be added to your prospects.
- Career: the save file is checked for its version before loading, and a bad file no longer half-loads.

### Known issues
- AI v AI matches are a little high-scoring (about 5.5 goals per 5-minute match). Balance continues in v0.3.
- Sprite pixels are no longer an exact multiple of screen pixels at 1080p (players are drawn at true size), so a few pixel rows are one screen pixel thicker than others.
- One 15-pose batch for body O29 is still missing (it falls back to its neighbouring direction).
- No human pad playtest yet of the new feel.

## v0.1.0 (2026-11-24): first playable

The first build has every pillar in rough form. Expect rough edges; tuning comes from playing it.

### New
- **Project:** Unreal Engine 5.8 C++ project with Git LFS for art and Unreal binaries. The owner's nine art packs are in `ArtSource/Packs`, untouched.
- **Look:** the owner's 93 stadiums (daylight, evening, floodlit) as the pitch, with a close diagonal camera pulled out a touch from the SNES classics (about 40 m across). Crisp pixels everywhere: nearest sampling, no AA, no bloom, no motion blur, no tone mapping.
- **Sprite pipeline (PixelLab static poses only):**
  - 25 base characters: 16 outfield, 4 keepers, a referee, a linesman and 3 managers, from the owner's idles.
  - 8-direction rotations of each idle.
  - Up to 46 poses per character, each a single still drawn from a skeleton defined in our own code. No PixelLab animation.
  - Automatic QA: alpha, stray pixels, baked-in balls, doubled figures, size, palette clamp. Contact sheets for review.
  - A wave 2 adds 16 more bodies and 4 more keepers with all 8 directions generated natively.
- **Kits:** one pose set serves every club. Template-kit pixels are recoloured at run time into each club's home, away and keeper kits, including stripes, hoops and halves.
- **Match:** 11 v 11 with AI, keepers that position, dive, catch and parry, and headers.
  - Slide and standing tackles; fouls, free kicks, penalties, yellow and red cards.
  - Throw-ins, corners, goal kicks, kick-offs, half time and full time.
  - Posts and crossbar.
  - Referee and two assistants who follow play, whistle, show cards and raise the flag.
- **Talent you can see:** pace, acceleration, agility, ball control, passing, shooting and reactions map onto very wide, non-linear differences in speed, turning, touch, accuracy and reaction time. Animation speed scales with pace and agility. Run cycles advance with distance covered, so feet stay planted.
- **Controls:** pad first (pass, lob, through ball, hold-to-power shot, slide, switch, sprint), keyboard fallback. Control follows the ball to the receiver, and the defender switches automatically when the opposition breaks away.
- **HUD:** pixel-font scoreboard with crests, clock, nameplates, shot-power bar, minimap, event banners.
- **Career:**
  - Endless seasons across five English tiers (Premier Division to National League, 116 clubs; the owner's 93 plus generated non-league sides). Fictional names.
  - Two cups.
  - Board confidence, mid-season sackings, automatic sacking on relegation, reputation and job offers every summer.
  - Transfers with AI clubs bidding against you, player choice by wage and stature, transfer windows, listing and selling.
  - Youth academy intakes, worldwide regens, retirements and ageing.
  - Scouting network across 12 world regions with hidden stats; watch youth matches and sign the kids who stand out.
  - Play every match, manage it (8x "dots" sim that slows to full sprites for highlights), or take an instant result.
  - Local save file.
- **Menus:** title, main menu, friendly setup, pause, results, and the full career office (squad, player card, tactics with the owner's club shirts, tables, fixtures, transfers, academy, scouting, prospects, club and board, history, job offers). All pad-driven, on the owner's broadcast backgrounds.
- **Audio (PixelLab):** kicks, headers, bounces, net, post, catches, slides, three whistles, crowd roar, "ooh", groan, crowd ambience, menu blips, title and menu chiptune loops.
- **Tooling:** data build, atlas build and QA, PixelLab production runner (resumable, parallel, budget-capped), headless match test (`-pfsimtest=N`), headless career test (`-pfcareertest=N`), screenshot capture.

### Known issues
- Not yet tuned against a human holding a pad: shot power, pass assist and switching need a playtest.
- A few PixelLab poses still carry small artefacts; QA drops the worst, and the game falls back to a neighbouring direction or the idle.
- Managed matches pick the best XI automatically; no manual lineup or substitutions yet.
- No contract talks yet (user contracts auto-renew), no playoffs, no injuries shown in-match.
- Generated non-league clubs have no crest art (a coloured badge stands in).
