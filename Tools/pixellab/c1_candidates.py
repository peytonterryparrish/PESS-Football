"""v0.11 art restart: 40 animation takes per action for character 1 of the NOV 28 pack (short black hair, claret and
sky-blue kit; his keeper in green). Each take starts from the owner's own key pose for that action (scaled so every
pose keeps the same body size), animated by PixelLab animate-with-text-v3. The owner marks No / Yes / Best per take;
only Bests go into the game.
  python Tools/pixellab/c1_candidates.py [action ...] [--n=40]
Output: ArtWork/c1_candidates/<action>/<NN>/f00.png... + meta.json"""
import os, sys, json, random, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
PACK = os.path.join(ROOT, "ArtSource", "Packs", "NOV28", "NEW ART ASSESTS NOV 28")
OUT = os.path.join(ROOT, "ArtWork", "c1_candidates")
ST = "superstar96_player_sprites_transparent_pngs_v3/01_8_Directions_Tight/"
FP = "superstar96_40_actions_transparent_pngs/01_Field_Player_Attacking_Tight/"
FD = "superstar96_40_actions_transparent_pngs/02_Field_Player_Defending_Reactions_Tight/"
GS = "superstar96_40_actions_transparent_pngs/03_Goalkeeper_Saves_Blocks_Tight/"
GD = "superstar96_40_actions_transparent_pngs/04_Goalkeeper_Distribution_Reactions_Tight/"
AN = "superstar96_player_sprites_transparent_pngs_v3/02_Animations_Tight/"
SCALE = 100 / 346.0          # stance height 346 px -> 100 px body on every pose

WHO = {"P": "a detailed retro 16-bit footballer with short black hair, claret shirt with sky blue sleeves, white shorts, white socks with claret and sky hoops, black boots",
       "K": "a detailed retro 16-bit goalkeeper with short black hair, long-sleeved green jersey, white gloves, black shorts, green socks, black boots"}
RULES = "Keep his exact face, hair, kit colours, body size and pixel art style in every frame. His head stays visible. No ball, no shadow, no text."

# action: (who, key pose, loop, frames, canvas, x position, dt, take, variations)
SPEC = {
 # ---- field player: movement ----
 "idle":      ("P", ST + "stance_01_front.png", True, 8, 128, .5, .14, "standing idle on the spot facing the camera, breathing, small weight shifts",
               ["relaxed, arms loose", "alert on his toes, slight bounce", "hands to hips then loose", "rolling his shoulders", "calm breathing", "bobbing, waiting for a pass", "shaking out his arms", "slight sway side to side"]),
 "walk":      ("P", AN + "walk_01_front_right.png", True, 8, 128, .5, .12, "walking in place towards the front right, a natural walk cycle",
               ["relaxed, small arm swing", "purposeful stride", "slow casual walk", "brisk walk, slight lean", "tired walk, shoulders down", "confident walk, chest out"]),
 "run":       ("P", AN + "run_01_front.png", True, 8, 128, .5, .07, "running in place, a smooth looping run cycle, knees lifting, arms driving",
               ["15 degree forward lean, heel kicking up behind", "steady jog, arms bent at 90 degrees", "fast run, both feet off the ground mid-stride", "athletic run, high knees", "relaxed loose run", "long stride, compact arms", "bouncy springy run"]),
 "sprint":    ("P", AN + "sprint_01_right.png", True, 8, 128, .5, .065, "sprinting flat out in place to the right, a looping sprint cycle, big strides, fists pumping",
               ["25 degree lean, arms to chin height", "long powerful stride", "explosive, high knees", "body low, head steady", "sprinter form, arms fast and straight"]),
 "turn":      ("P", ST + "stance_03_right.png", False, 8, 128, .5, .08, "running player turning around to run the other way: plants his foot, drops his hips, swivels round and pushes off",
               ["sharp 180 degree turn", "rounded turn, staying low", "quick spin", "check back on the plant foot"]),
 "stop":      ("P", AN + "sprint_03_right_mid.png", False, 8, 128, .5, .08, "running player braking to a stop: braking steps, leaning back, arms out, settling into a balanced stance",
               ["sharp plant and brake", "slows to a jog then stands", "skidding stop", "controlled stop, ready to go again"]),
 # ---- field player: on the ball ----
 "dribble":   ("P", FP + "fp_01_dribble_stride.png", True, 8, 128, .5, .09, "dribbling in place with short quick steps and little touches with the outside of the foot, but draw no ball",
               ["head down, arms out for balance", "close control, body over the ball", "dribbling at speed, pushing it ahead", "jinking, light on his feet", "head up, scanning", "low centre of gravity, quick feet"]),
 "pass":      ("P", FP + "fp_02_short_pass.png", False, 8, 128, .5, .07, "playing a side-foot pass: swings the kicking leg through, inside of the foot, short follow-through, back to balance",
               ["crisp and compact", "relaxed one-touch pass", "weighted pass, arms out", "first-time pass on the move"]),
 "cross":     ("P", FP + "fp_03_long_lofted_cross.png", False, 10, 128, .45, .08, "a long lofted cross: from this follow-through he lands, steps through and recovers to a balanced stance (begin with the leg swinging up through the ball)",
               ["whipped cross", "high hanging ball", "driven long pass", "raking switch of play"]),
 "shot":      ("P", FP + "fp_04_power_shot_windup.png", False, 10, 128, .45, .07, "a powerful shot: from this wind-up he swings the kicking leg through hard with the laces, big high follow-through, lands on the kicking foot",
               ["laces drive, arms out", "full-blooded, body leaving the grass", "thunderbolt, follow-through above the hip", "compact powerful strike"]),
 "finesse":   ("P", FP + "fp_06_curled_finesse_shot.png", False, 10, 128, .45, .08, "a curled finesse shot with the inside of the foot: wraps the foot round, leans over, follow-through across the body",
               ["placed into the far corner", "smooth curling strike", "leaning over the ball", "delicate side-foot curler"]),
 "volley":    ("P", FP + "fp_07_midair_side_volley.png", False, 10, 160, .5, .08, "a side volley: body tilted away, kicking leg swings horizontally at hip height, then lands",
               ["arms wide for balance", "leaning far back", "jumping volley", "half volley, knee over"]),
 "bicycle":   ("P", FP + "fp_08_overhead_bicycle_kick.png", False, 12, 160, .5, .08, "an overhead bicycle kick: in mid-air on his back, legs scissor over his head, he falls onto the grass and gets up",
               ["spectacular scissor kick", "acrobatic overhead kick", "landing on his hands", "high leap"]),
 "header":    ("P", FP + "fp_09_vertical_jumping_header.png", False, 10, 128, .5, .09, "a jumping header: rises with arms up, snaps forward at the waist, head leads, then lands",
               ["powerful leap", "glancing header", "towering header, knees up", "standing header, small jump"]),
 "dive_header": ("P", FP + "fp_10_diving_header.png", False, 12, 160, .5, .08, "a diving header: flies forward horizontally, head first, lands on his chest and hands, gets up",
               ["full-length dive", "brave low dive", "flying header at full stretch", "lands and slides on the grass"]),
 "chest":     ("P", FD + "fp_11_chest_trap_control.png", False, 8, 128, .5, .1, "chest control: chest out, arms back and wide, cushions the ball then looks down to his feet",
               ["leaning back to cushion", "quick chest-down then step", "upright, arms wide"]),
 "toe_poke":  ("P", "fp_25_toepoke_lunge.png", False, 8, 160, .5, .08, "a stretching toe-poke: lunges with the leg fully extended to poke with the toe, then recovers upright",
               ["desperate stretch", "quick poke", "long lunge on the grass"]),
 # ---- field player: defending and reactions ----
 "tackle":    ("P", FD + "fp_12_standing_tackle_lung.png" if False else FD + "fp_12_standing_tackle_lunge.png", False, 8, 128, .5, .08, "a standing tackle: long lunge, leg stabbed across to poke the ball away, then recovers upright",
               ["poking toe", "block tackle, both feet planted", "lunging, arms out"]),
 "slide":     ("P", FD + "fp_13_slide_tackle.png", False, 12, 160, .4, .07, "a feet-first sliding tackle: slides along the grass on his hip, lead leg straight, then stops and pushes himself back up",
               ["long fast slide", "low and late, leg stretched", "short sharp slide, arm out", "classic 1990s slide", "clean slide, springs up"]),
 "jockey":    ("P", FD + "fp_14_defensive_jockey_crouch.png", True, 8, 128, .5, .1, "jockeying in place: low side-on crouch, knees bent, small shuffling steps, ready to tackle",
               ["patient, eyes on the ball", "aggressive closing down", "side-stepping on his toes", "crouched and ready"]),
 "shield":    ("P", FD + "fp_15_shoulder_barge_shield.png", True, 8, 128, .5, .1, "shielding and leaning into an opponent with his shoulder, arm out, small steps",
               ["strong shoulder barge", "holding off a defender", "arm across, backing in"]),
 "throwin":   ("P", FD + "fp_16_throwin_windup.png", False, 10, 128, .5, .1, "a throw-in: arms behind his head, back arched, throws forward, arms finish straight out in front, both feet down, but draw no ball",
               ["long throw, big arch", "short quick throw", "step-in throw"]),
 "celebrate": ("P", FD + "fp_18_goal_celebration_fistpump.png", False, 12, 128, .5, .12, "goal celebration: punching the air, roaring, then running off happy",
               ["double fist pump", "jumping fist pump", "arms out like an aeroplane", "finger pointing to the sky", "knee slide feel, arms wide", "kissing the badge then arms up"]),
 "fall":      ("P", FD + "fp_19_stumble_fouled.png", False, 12, 160, .4, .09, "fouled and falling: stumbles forward, falls onto the grass, lies a moment, then gets back up",
               ["falls forward on his front", "falls sideways and rolls", "goes down hard", "dramatic fall, arms out"]),
 "tired":     ("P", FD + "fp_20_exhausted_hands_on_knees.png", True, 8, 128, .5, .14, "exhausted, bent over with hands on knees, breathing heavily",
               ["heavy breathing", "head hanging", "shaking his head"]),
 # ---- goalkeeper ----
 "gk_ready":  ("K", "gk_ready_08_front_left.png", True, 8, 128, .5, .12, "goalkeeper ready stance: knees bent, gloves out in front at hip height, bouncing lightly on his toes",
               ["calm small bounce", "alert, shifting weight", "crouched lower, gloves open", "set and still, tiny bounce"]),
 "gk_shuffle": ("K", GD + "gk_11_side_shuffle_footwork.png", True, 8, 128, .5, .1, "goalkeeper side-shuffle in place, feet never crossing, gloves up",
               ["quick small steps", "wide set position", "low and balanced"]),
 "gk_backpedal": ("K", GD + "gk_12_retreating_backpedal.png", True, 8, 128, .5, .1, "goalkeeper back-pedalling in place, eyes up on a high ball, arms out",
               ["quick back-pedal", "turning his hips", "calm retreat"]),
 "gk_catch":  ("K", GS + "gk_01_standing_chest_catch.png", False, 8, 128, .5, .1, "goalkeeper catching at the chest: gloves together, elbows in, clutches it to his body, but draw no ball",
               ["clean catch", "catch and clutch", "step into the catch"]),
 "gk_scoop":  ("K", GS + "gk_02_low_scoop_gather.png", False, 8, 128, .5, .12, "goalkeeper gathering a low ball: on one knee, scoops it into his chest and stands up, but draw no ball",
               ["kneeling scoop", "bending scoop", "smother then rise"]),
 "gk_high":   ("K", GS + "gk_03_high_jump_catch.png", False, 10, 128, .5, .1, "goalkeeper leaping to catch a high ball above his head, one knee up, then lands, but draw no ball",
               ["claims at full stretch", "confident high catch", "jumps off one foot"]),
 "gk_tip":    ("K", GS + "gk_04_one_hand_fingertip_save.png", False, 12, 160, .5, .08, "goalkeeper flying fingertip save: full stretch dive to the top corner, lands on his side, gets up",
               ["spectacular full stretch", "one hand to the corner", "acrobatic, legs together", "powerful leap"]),
 "gk_punch":  ("K", GS + "gk_05_two_hand_overhead_punch.png", False, 10, 128, .5, .09, "goalkeeper leaping to punch the ball clear with both fists, then lands",
               ["two-fist punch", "leaping punch, knee up", "powerful punch away"]),
 "gk_punch1": ("K", GS + "gk_06_one_hand_punch_clear.png", False, 10, 128, .5, .09, "goalkeeper one-fist punch clear above his head, then lands",
               ["one-fist punch", "stretching punch", "jumps through a crowd"]),
 "gk_parry":  ("K", GS + "gk_07_reflex_parry_deflect.png", False, 10, 128, .5, .08, "goalkeeper reflex parry: hands snap up to push the ball away, then recovers",
               ["point-blank reflex", "palm away", "both hands block"]),
 "gk_spread": ("K", GS + "gk_08_1v1_spread_block.png", False, 10, 160, .5, .08, "goalkeeper one-on-one spread block: goes down spreading arms and legs wide, then gets up",
               ["star jump block", "low spread", "brave block"]),
 "gk_dive_low": ("K", GS + "gk_10_sideways_smother_lunge.png", False, 12, 160, .5, .075, "goalkeeper low dive: flies sideways close to the grass, arms reaching, lands on his side, then gets up",
               ["full stretch along the ground", "quick and precise", "smothering dive", "spring off the near foot"]),
 "gk_cradle": ("K", GS + "gk_09_grounded_ball_cradle.png", False, 10, 160, .5, .12, "goalkeeper on the grass cradling the ball to his chest, curls round it, then gets up, but draw no ball",
               ["safe hold", "rolls and rises", "quick up"]),
 "gk_throw":  ("K", GD + "gk_13_overarm_throw_windup.png", False, 10, 128, .5, .1, "goalkeeper overarm throw: arm back, long step, releases, follows through, but draw no ball",
               ["bowling overarm", "javelin style", "quick throw out"]),
 "gk_roll":   ("K", GD + "gk_15_underarm_bowling_roll.png", False, 10, 160, .5, .1, "goalkeeper underarm roll: bowls the ball along the grass, low follow-through, stands up, but draw no ball",
               ["smooth roll-out", "quick low roll", "bowling action"]),
 "gk_punt":   ("K", GD + "gk_16_punt_windup.png", False, 10, 128, .5, .08, "goalkeeper punt: drops the ball and kicks it on the volley, leg finishes at chest height, arms wide, but draw no ball",
               ["big booming punt", "drop-kick", "low driven punt"]),
 "gk_shout":  ("K", GD + "gk_18_directing_defense_shout.png", False, 10, 128, .5, .12, "goalkeeper shouting and pointing, organising his defence",
               ["pointing left then right", "waving his arm", "clapping and shouting"]),
 "gk_celebrate": ("K", GD + "gk_19_save_celebration_fistpump.png", False, 10, 128, .5, .12, "goalkeeper celebrating, fists pumping",
               ["double fist pump", "roaring", "arms up"]),
 "gk_conceded": ("K", GD + "gk_20_conceded_goal_disappointment.png", False, 10, 128, .5, .14, "goalkeeper dejected after conceding: hands on head, head drops, kicks the grass",
               ["hands on head", "slumped shoulders", "angry gesture"]),
 "gk_goalkick": ("K", "gk_ready_08_front_left.png", False, 14, 160, .5, .12, "goalkeeper taking a goal kick: steps back, runs up three strides, plants and kicks long with a big follow-through",
               ["measured run-up", "powerful strike", "arms wide on the kick", "confident long kick"]),
}

def key_pose(rel, canvas, x):
    im = Image.open(os.path.join(PACK, rel)).convert("RGBA"); im = im.crop(im.getbbox())
    w, h = max(1, round(im.width * SCALE)), max(1, round(im.height * SCALE))
    im = im.resize((w, h), Image.LANCZOS)
    im.putalpha(im.getchannel("A").point(lambda v: 255 if v > 110 else 0))
    cv = Image.new("RGBA", (canvas, canvas), (0, 0, 0, 0))
    cx = int(canvas * x); cv.paste(im, (min(max(0, cx - w // 2), canvas - w), canvas - 6 - h), im)
    return cv

def qa(ims):
    if any(im.getbbox() is None for im in ims): return "empty frame"
    from PIL import ImageChops
    moved = max(sum(1 for p in ImageChops.difference(ims[0], im).getchannel("A").point(lambda v: 255 if v > 100 else 0).getdata() if p) for im in ims[1:])
    return "" if moved >= 60 else "no motion"

EXTRAS = ["", "smooth, clean motion", "snappy readable key poses", "weighty and grounded", "ISS Deluxe style SNES timing",
          "exaggerated anticipation and follow-through", "subtle and realistic", "quick and sharp", "loose and fluid", "powerful and athletic"]

def prompts(action, n):
    var = SPEC[action][8]; take = SPEC[action][7]; out = []
    for i in range(n):
        v = var[i % len(var)]; e = EXTRAS[(i // len(var)) % len(EXTRAS)]
        out.append(", ".join(x for x in [take, v, e] if x))
    return out

def one(action, i, text, seed):
    who, rel, loop, fc, canvas, x, dt, _, _ = SPEC[action]
    d = os.path.join(OUT, action, "%02d" % i)
    if os.path.exists(os.path.join(d, "meta.json")): return action, i, "kept"
    ff = key_pose(rel, canvas, x)
    full = f"{WHO[who]}: {text}. {RULES}" + (" The animation loops: the last frame leads back into the first." if loop else "")
    body = {"first_frame": pl.b64img(ff), "action": full[:1000], "frame_count": fc, "seed": seed, "no_background": True}
    if loop: body["last_frame"] = pl.b64img(ff)
    for attempt in range(2):
        r = pl.run_job("/animate-with-text-v3", body, tag=f"c1_{action}_{i:02d}")
        ims = [pl.lone(pl.to_img(y)) for y in r["images"]]
        why = qa(ims)
        if not why: break
        body["seed"] += 1000
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
    json.dump({"action": action, "who": who, "pose": rel, "loop": loop, "frames": len(ims), "dt": dt, "prompt": full, "seed": seed, "qa": why},
              open(os.path.join(d, "meta.json"), "w"), indent=1)
    return action, i, len(ims)

if __name__ == "__main__":
    acts = [a for a in sys.argv[1:] if not a.startswith("--")] or list(SPEC)
    n = next((int(a[4:]) for a in sys.argv if a.startswith("--n=")), 40)
    for a in acts: key_pose(SPEC[a][1], SPEC[a][4], SPEC[a][5])     # fail fast on a missing pose
    # round-robin over actions so every action fills up together
    jobs = [(a, i, t, 1100 + i * 7) for i in range(n) for a in acts for t in [prompts(a, n)[i]]]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "16"))) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)
