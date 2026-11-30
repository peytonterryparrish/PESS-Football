"""v0.11 menu kit: the ISS Deluxe style front-end pieces the game draws, picked from the owner's NOV 28 UI packs.
  GameData/UI/nov28/<name>.png   frames, buttons, rows, icons, prompts (readable names)
  GameData/UI/nov28/kit.json     9-slice margins (texels) per frame, from the packs' UMG manifests / measured
  GameData/UI/font_pix.png/.json the expansion packs' 5x7 pixel alphabet (white face, navy outline, drop shadow)
  GameData/UI/font_gold.png/.json the Type_Currency gold glyphs (A-Z 0-9) for big titles
Sources: ArtWork/ui_nov28 (the 2x PNG renders of the SVGs, Tools/ui/render_svgs.py), the native hi-res PNG pack, and a few
SVGs re-rendered here with their baked placeholder text stripped (headless Chrome, as render_svgs.py).
  python -I Tools/ui/build_menu_kit.py"""
import json, os, re, shutil, subprocess, tempfile
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "ArtSource", "Packs", "NOV28", "NEW ART ASSESTS NOV 28")
REN = os.path.join(ROOT, "ArtWork", "ui_nov28")
HI = os.path.join(SRC, "superstar96_50_hires_dither_4k_transparent_pngs", "01_Native_HiRes_Transparent_PNGs")
OUT = os.path.join(ROOT, "GameData", "UI", "nov28")
CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"

def find(base, name):
    for d, _, fs in os.walk(base):
        if name in fs: return os.path.join(d, name)
    raise FileNotFoundError(name)

# ---- straight copies: dest name -> (base, file)
COPY = {
    # 9-slice panels (native hi-res dither frames)
    "panel_royal": (HI, "01_frame_royal_chrome_dither.png"),
    "panel_gold": (HI, "02_frame_gold_championship_ornate.png"),
    "panel_cyan": (HI, "03_frame_neon_cyan_arcade.png"),
    "panel_silver": (HI, "04_frame_brushed_silver_console.png"),
    "panel_crimson": (HI, "05_frame_derby_crimson_fire.png"),
    "banner_blue": (HI, "09_banner_royal_blue_blank_header.png"),
    "banner_flame": (HI, "10_banner_derby_flame_blank_slash.png"),
    "bar_trough": (HI, "11_empty_bar_silver_bezel_trough.png"),
    "bar_cyan": (HI, "12_empty_bar_neon_cyan_shell.png"),
    "bar_gold": (HI, "14_empty_bar_gold_championship_frame.png"),
    "strip_dither": (HI, "50_accent_dither_broadcast_backdrop.png"),
    "divider_chrome": (HI, "47_accent_chrome_speed_divider.png"),
    "corner_gold": (HI, "46_accent_gold_filigree_corner.png"),
    "title_superstar": (HI, "29_title_superstar_metallic_chrome.png"),
    "medal_ball": (HI, "31_icon_golden_soccer_ball_medallion.png"),
    "medal_trophy": (HI, "32_icon_championship_gold_trophy.png"),
    "medal_star": (HI, "36_symbol_golden_star_crest.png"),
    "medal_shield": (HI, "40_symbol_royal_crowned_shield.png"),
    "medal_laurel": (HI, "39_symbol_golden_laurel_wreath.png"),
    "vfx_starburst": (HI, "22_vfx_golden_goal_starburst.png"),
    "vfx_speed": (HI, "24_vfx_kinetic_speed_lines.png"),
    # pixel buttons, frames, sliders (expansion packs)
    "btn_normal": (REN, "btn_state_normal_empty.png"),
    "btn_selected": (REN, "btn_state_selected_empty.png"),
    "frame_blue": (REN, "frame_9slice_blue_dither.png"),
    "frame_gold": (REN, "frame_9slice_gold_bevel.png"),
    "slider_track": (REN, "slider_track_empty.png"),
    "slider_knob": (REN, "slider_knob_gold.png"),
    "toggle_on": (REN, "toggle_switch_on.png"),
    "toggle_off": (REN, "toggle_switch_off.png"),
    "stars_1": (REN, "team_rating_stars_1.png"), "stars_2": (REN, "team_rating_stars_2.png"), "stars_3": (REN, "team_rating_stars_3.png"),
    "stars_4": (REN, "team_rating_stars_4.png"), "stars_5": (REN, "team_rating_stars_5.png"),
    "kit_home": (REN, "kit_preview_home_jersey.png"),
    "portrait_frame": (REN, "player_portrait_frame_empty.png"),
    "ico_sub_in": (REN, "icon_sub_in_arrow.png"), "ico_sub_out": (REN, "icon_sub_out_arrow.png"),
    "ico_injury": (REN, "icon_injury_cross.png"), "ico_goal": (REN, "icon_goal_ball.png"), "ico_trophy_px": (REN, "icon_trophy_cup.png"),
    "ico_whistle": (REN, "icon_whistle.png"),
    "ribbon_blue": (REN, "ribbon_header_strip_blue.png"), "ribbon_gold": (REN, "ribbon_header_strip_gold.png"),
    "crest_template": (REN, "badge_shield_crest_template.png"),
    "inbox_unread": (REN, "inbox_unread_mail_icon.png"),
    "ico_globe": (REN, "youth_scout_network_globe.png"),
    "ico_coins": (REN, "icon_coin_stack.png"), "ico_contract": (REN, "icon_contract_scroll.png"),
    # modulators: selectors, position tags, title FX, backdrop tile
    "sel_cyan": (REN, "row_selected_highlight_frame.png"),
    "sel_gold": (REN, "row_active_yellow_focus_frame.png"),
    "pos_gk": (REN, "pos_strip_gk_purple.png"), "pos_df": (REN, "pos_strip_df_green.png"),
    "pos_mf": (REN, "pos_strip_mf_amber.png"), "pos_fw": (REN, "pos_strip_fw_rose.png"),
    "bg_grid": (REN, "title_blue_grid_bg_tile.png"),
    "title_flame": (REN, "title_flame_streak_backing.png"),
    "title_ball": (REN, "title_gold_ball_emblem_blank.png"),
    "title_slash": (REN, "title_red_kinetic_slash.png"),
    "panel_cyan_navy": (REN, "panel_9slice_cyan_navy.png"),
    "panel_silver_bezel": (REN, "panel_9slice_silver_bezel.png"),
    "pointer_left": (REN, "btn_yellow_pointer_left.png"),
    "arrow_right": (REN, "pitch_attack_arrow_right_yellow.png"),
    "mood_1": (REN, "form_face_01_peak_red.png"), "mood_2": (REN, "form_face_02_good_orange.png"), "mood_3": (REN, "form_face_03_normal_yellow.png"),
    "mood_4": (REN, "form_face_04_poor_cyan.png"), "mood_5": (REN, "form_face_05_worst_gray.png"),
    # ISS cores: P1 / CPU, VS
    "badge_p1": (REN, "12_badge_p1_greenblue.png"), "badge_cpu": (REN, "13_badge_cpu_magenta.png"),
    "vs": (REN, "36_emblem_vs_chrome.png"), "vs_fiery": (REN, "10_vs_fiery_emblem.png"),
    "promo_up": (REN, "036_promotion_up_badge.png"), "rel_down": (REN, "037_relegation_down_badge.png"),
    "ico_floppy": (REN, "097_retro_floppy_save.png"), "ico_gear": (REN, "098_chrome_settings_gear.png"), "ico_dice": (REN, "100_random_shuffle_dice.png"),
    "ico_esc": (REN, "092_keycap_esc.png"), "ico_whistle_hd": (REN, "049_coach_metal_whistle.png"), "ico_calendar_hd": (REN, "038_retro_calendar_tile.png"),
    "ico_trophy_hd": (REN, "031_gold_cup_trophy.png"), "ico_shield_hd": (REN, "032_silver_league_shield.png"), "ico_clipboard": (REN, "044_tactical_clipboard.png"),
    "ico_stadium": (REN, "056_retro_stadium_bowl.png"), "ico_ticket": (REN, "058_matchday_ticket_stub.png"), "ico_motm": (REN, "090_motm_shield.png"),
    "ico_padlock": (REN, "099_locked_mode_padlock.png"), "ico_cone": (REN, "041_agility_cone.png"), "ico_star5": (REN, "080_wonderkid_5star_crest.png"),
    # club-sim icons (Steam4K hub)
    "ico_home": (REN, "29_icon_home_hub.png"), "ico_mail": (REN, "30_icon_inbox_mail.png"), "ico_squad": (REN, "31_icon_squad_kit.png"),
    "ico_tactics": (REN, "32_icon_tactics_board.png"), "ico_transfers": (REN, "33_icon_transfers.png"), "ico_trophy": (REN, "34_icon_competitions.png"),
    "ico_calendar": (REN, "35_icon_calendar.png"), "ico_finance": (REN, "36_icon_club_finances.png"), "ico_options": (REN, "37_icon_pc_options.png"),
    "ico_scout": (REN, "38_icon_scout_binoc.png"),
    "ico_cup": (REN, "31_icon_league_cup.png"), "ico_cone2": (REN, "29_icon_training_cone.png"), "ico_ticket2": (REN, "36_icon_match_ticket.png"),
    "ico_bolt": (REN, "35_icon_energy_bolt.png"),
    # currency
    "ico_gbp": (REN, "Curr_GBP.png"), "ico_briefcase": (REN, "Cash_Briefcase.png"), "ico_wage": (REN, "Cash_WageCheck.png"),
}

# ---- SVGs re-rendered with their placeholder text stripped: dest -> svg file name
STRIP = {
    "row_gk": "row_gk_purple_gradient.svg", "row_df": "row_df_green_gradient.svg", "row_mf": "row_mf_amber_gradient.svg",
    "row_fw": "row_fw_rose_gradient.svg", "row_home": "row_home_royal_blue_bar.svg", "row_away": "row_away_emerald_green_bar.svg",
    "row_header": "row_header_cyan_player_bar.svg", "row_sub": "row_sub_bench_dark_bar.svg",
    "chrome_ribbon": "title_chrome_ribbon_banner.svg",
    "frame_silver": "01_frame_silver_bevel.svg", "frame_royal_stat": "02_frame_royal_stat_box.svg",
    "dialog_royal": "001_royal_dialog_frame.svg", "sel_p1": "002_cyan_p1_selector.svg", "sel_cpu": "003_lime_cpu_selector.svg",
    "nav_active": "03_pc_nav_item_active.svg", "nav_idle": "04_pc_nav_item_idle.svg",
    "top_bar": "01_pc_top_command_bar.svg", "footer_bar": "07_pc_footer_prompt_bar.svg",
    "nameplate_p1": "08_nameplate_p1_blue.svg", "nameplate_cpu": "09_nameplate_cpu_crimson.svg",
    "btn_gold": "23_btn_quick_sim_gold.svg", "btn_green": "21_btn_play_match.svg", "btn_red": "24_btn_cancel_red.svg",
}
TEXT_RE = [re.compile(r"<text\b[^>]*>.*?</text>", re.S),
           # pixel-glyph text: a crispEdges group holding only <g fill=..><rect/>..</g> groups
           re.compile(r'<g shape-rendering="crispEdges">\s*(?:<g fill="[^"]*"(?: opacity="[^"]*")?>(?:<rect [^>]*/>)+</g>\s*)+</g>')]

def svg_size(s):
    m = re.search(r'viewBox="\s*[-\d.]+[ ,]+[-\d.]+[ ,]+([\d.]+)[ ,]+([\d.]+)', s)
    return round(float(m.group(1))), round(float(m.group(2)))

def render_stripped(name, svgname, tmp):
    path = find(SRC, svgname)
    s = open(path, encoding="utf-8").read()
    for r in TEXT_RE: s = r.sub("", s)
    w, h = svg_size(s)
    sp = os.path.join(tmp, name + ".svg"); open(sp, "w", encoding="utf-8").write(s)
    out = os.path.join(OUT, name + ".png")
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--default-background-color=00000000",
                    "--force-device-scale-factor=2", f"--window-size={w},{h}", f"--user-data-dir={tmp}/prof",
                    f"--screenshot={out}", "file:///" + sp.replace("\\", "/")], capture_output=True, timeout=120)
    return os.path.exists(out)

def crops():
    """Pad prompt glyphs cut from the expansion prompts (the circle/pill without its baked verb), W/D/L pills, L/R arrows."""
    def cut(src, box, dst):
        im = Image.open(find(REN, src)).convert("RGBA").crop(box)
        bb = im.getbbox(); im = im.crop(bb) if bb else im
        im.save(os.path.join(OUT, dst + ".png"))
    for b, f in (("a", "prompt_btn_a_pass.png"), ("b", "prompt_btn_b_shoot.png"), ("x", "prompt_btn_x_lob.png"), ("y", "prompt_btn_y_sprint.png")):
        cut(f, (0, 0, 96, 96), "pad_" + b)
    for b, f in (("l", "prompt_btn_l_switch.png"), ("r", "prompt_btn_r_tackle.png"), ("st", "prompt_btn_start_pause.png")):
        cut(f, (0, 0, 132, 80), "pad_" + b)
    for d in ("up", "down", "left", "right", "neutral"): shutil.copyfile(find(REN, f"prompt_dpad_{d}.png"), os.path.join(OUT, f"pad_dpad_{d}.png"))
    im = Image.open(find(REN, "form_streak_wdlww_strip.png")).convert("RGBA"); w = im.width / 5
    for i, n in ((0, "form_w"), (1, "form_d"), (2, "form_l")):
        c = im.crop((int(i * w) + 6, 0, int((i + 1) * w) - 2, im.height)); bb = c.getbbox(); c.crop(bb).save(os.path.join(OUT, n + ".png"))
    im = Image.open(find(REN, "selector_arrows_lr.png")).convert("RGBA"); w = im.width // 2
    for i, n in ((0, "arrow_l"), (1, "arrow_r")):
        c = im.crop((i * w, 0, (i + 1) * w, im.height)); bb = c.getbbox(); c.crop(bb).save(os.path.join(OUT, n + ".png"))

# 9-slice margins in texels of the PNG: [left, top, right, bottom]; "tile" edges repeat (dithered bevels), else stretch;
# "orn" = a centred top ornament redrawn once at its own size (the hi-res frames' gold tab)
NINE = {
    "panel_royal": {"m": [72, 72, 72, 72], "tile": 1, "seg": [80, 288], "orn": [316, 0, 136, 72], "ornb": [316, 440, 136, 72]},
    "panel_gold": {"m": [72, 72, 72, 72], "tile": 1, "seg": [80, 288], "orn": [316, 0, 136, 72], "ornb": [316, 440, 136, 72]},
    "panel_cyan": {"m": [72, 72, 72, 72], "tile": 1, "seg": [80, 288], "orn": [316, 0, 136, 72], "ornb": [316, 440, 136, 72]},
    "panel_silver": {"m": [72, 72, 72, 72], "tile": 1, "seg": [80, 288], "orn": [316, 0, 136, 72], "ornb": [316, 440, 136, 72]},
    "panel_crimson": {"m": [72, 72, 72, 72], "tile": 1, "seg": [80, 288], "orn": [316, 0, 136, 72], "ornb": [316, 440, 136, 72]},
    "btn_normal": {"m": [20, 20, 20, 24], "tile": 1},
    "btn_selected": {"m": [20, 20, 20, 24], "tile": 1},
    "frame_blue": {"m": [24, 24, 24, 24], "tile": 1},
    "frame_gold": {"m": [24, 24, 24, 24], "tile": 1},
    "sel_cyan": {"m": [24, 24, 24, 24]},
    "sel_gold": {"m": [24, 24, 24, 24]},
    "panel_cyan_navy": {"m": [32, 32, 32, 32]},
    "panel_silver_bezel": {"m": [32, 32, 32, 32]},
    "row_gk": {"m": [12, 12, 12, 12]}, "row_df": {"m": [12, 12, 12, 12]}, "row_mf": {"m": [12, 12, 12, 12]}, "row_fw": {"m": [12, 12, 12, 12]},
    "row_home": {"m": [12, 12, 12, 12]}, "row_away": {"m": [12, 12, 12, 12]}, "row_header": {"m": [12, 12, 12, 12]}, "row_sub": {"m": [12, 12, 12, 12]},
    "strip_dither": {"m": [8, 12, 8, 8]},
    "bar_trough": {"m": [40, 40, 40, 40]}, "bar_cyan": {"m": [40, 40, 40, 40]}, "bar_gold": {"m": [40, 40, 40, 40]},
    "banner_blue": {"m": [120, 60, 120, 60]}, "banner_flame": {"m": [120, 60, 120, 60]},
    "ribbon_blue": {"m": [40, 16, 40, 16]}, "ribbon_gold": {"m": [40, 16, 40, 16]},
    "slider_track": {"m": [16, 16, 16, 16]},
    "dialog_royal": {"m": [36, 52, 36, 36]}, "frame_silver": {"m": [40, 40, 40, 40]},
    "nav_active": {"m": [40, 24, 24, 24]}, "nav_idle": {"m": [40, 24, 24, 24]},
    "top_bar": {"m": [40, 24, 40, 24]}, "footer_bar": {"m": [40, 24, 40, 24]},
    "nameplate_p1": {"m": [32, 24, 32, 24]}, "nameplate_cpu": {"m": [32, 24, 32, 24]},
    "btn_gold": {"m": [32, 32, 32, 32]}, "btn_green": {"m": [32, 32, 32, 32]}, "btn_red": {"m": [32, 32, 32, 32]},
}

# ---- 5x7 pixel alphabet (extracted from the expansion packs' rect glyphs; the few they never spell are drawn to match)
G = {
 'A': ['.###.', '#...#', '#...#', '#####', '#...#', '#...#', '#...#'], 'B': ['####.', '#...#', '#...#', '####.', '#...#', '#...#', '####.'],
 'C': ['.###.', '#...#', '#....', '#....', '#....', '#...#', '.###.'], 'D': ['###..', '#..#.', '#...#', '#...#', '#...#', '#..#.', '###..'],
 'E': ['#####', '#....', '#....', '####.', '#....', '#....', '#####'], 'F': ['#####', '#....', '#....', '####.', '#....', '#....', '#....'],
 'G': ['.###.', '#...#', '#....', '#.###', '#...#', '#...#', '.###.'], 'H': ['#...#', '#...#', '#...#', '#####', '#...#', '#...#', '#...#'],
 'I': ['###', '.#.', '.#.', '.#.', '.#.', '.#.', '###'], 'J': ['..###', '...#.', '...#.', '...#.', '...#.', '#..#.', '.##..'],
 'K': ['#...#', '#..#.', '#.#..', '##...', '#.#..', '#..#.', '#...#'], 'L': ['#....', '#....', '#....', '#....', '#....', '#....', '#####'],
 'M': ['#...#', '##.##', '#.#.#', '#.#.#', '#...#', '#...#', '#...#'], 'N': ['#...#', '##..#', '#.#.#', '#..##', '#...#', '#...#', '#...#'],
 'O': ['.###.', '#...#', '#...#', '#...#', '#...#', '#...#', '.###.'], 'P': ['####.', '#...#', '#...#', '####.', '#....', '#....', '#....'],
 'Q': ['.###.', '#...#', '#...#', '#...#', '#.#.#', '#..#.', '.##.#'], 'R': ['####.', '#...#', '#...#', '####.', '#.#..', '#..#.', '#...#'],
 'S': ['.####', '#....', '#....', '.###.', '....#', '....#', '####.'], 'T': ['#####', '..#..', '..#..', '..#..', '..#..', '..#..', '..#..'],
 'U': ['#...#', '#...#', '#...#', '#...#', '#...#', '#...#', '.###.'], 'V': ['#...#', '#...#', '#...#', '#...#', '#...#', '.#.#.', '..#..'],
 'W': ['#...#', '#...#', '#...#', '#.#.#', '#.#.#', '##.##', '#...#'], 'X': ['#...#', '#...#', '.#.#.', '..#..', '.#.#.', '#...#', '#...#'],
 'Y': ['#...#', '#...#', '.#.#.', '..#..', '..#..', '..#..', '..#..'], 'Z': ['#####', '....#', '...#.', '..#..', '.#...', '#....', '#####'],
 '0': ['.###.', '#...#', '#..##', '#.#.#', '##..#', '#...#', '.###.'], '1': ['.#.', '##.', '.#.', '.#.', '.#.', '.#.', '###'],
 '2': ['.###.', '#...#', '....#', '..##.', '.#...', '#....', '#####'], '3': ['####.', '....#', '....#', '.###.', '....#', '....#', '####.'],
 '4': ['...#.', '..##.', '.#.#.', '#..#.', '#####', '...#.', '...#.'], '5': ['#####', '#....', '####.', '....#', '....#', '#...#', '.###.'],
 '6': ['.###.', '#....', '####.', '#...#', '#...#', '#...#', '.###.'], '7': ['#####', '....#', '...#.', '..#..', '.#...', '.#...', '.#...'],
 '8': ['.###.', '#...#', '#...#', '.###.', '#...#', '#...#', '.###.'], '9': ['.###.', '#...#', '#...#', '.####', '....#', '...#.', '.##..'],
 '!': ['#', '#', '#', '#', '#', '.', '#'], '?': ['.###.', '#...#', '....#', '..##.', '..#..', '.....', '..#..'],
 '$': ['..#..', '.####', '#.#..', '.###.', '..#.#', '####.', '..#..'], '+': ['.....', '..#..', '..#..', '#####', '..#..', '..#..', '.....'],
 '-': ['....', '....', '....', '####', '....', '....', '....'], '/': ['....#', '...#.', '...#.', '..#..', '.#...', '.#...', '#....'],
 '.': ['.', '.', '.', '.', '.', '.', '#'], ',': ['..', '..', '..', '..', '..', '.#', '.#', '#.'], ':': ['.', '#', '.', '.', '.', '#', '.'],
 ';': ['..', '.#', '..', '..', '..', '.#', '.#', '#.'], "'": ['#', '#', '.', '.', '.', '.', '.'], '"': ['#.#', '#.#', '...', '...', '...', '...', '...'],
 '(': ['..#', '.#.', '#..', '#..', '#..', '.#.', '..#'], ')': ['#..', '.#.', '..#', '..#', '..#', '.#.', '#..'],
 '[': ['##', '#.', '#.', '#.', '#.', '#.', '##'], ']': ['##', '.#', '.#', '.#', '.#', '.#', '##'],
 '<': ['...#', '..#.', '.#..', '#...', '.#..', '..#.', '...#'], '>': ['#...', '.#..', '..#.', '...#', '..#.', '.#..', '#...'],
 '=': ['....', '....', '####', '....', '####', '....', '....'], '*': ['.....', '#.#.#', '.###.', '#####', '.###.', '#.#.#', '.....'],
 '%': ['##..#', '##..#', '...#.', '..#..', '.#...', '#..##', '#..##'], '&': ['.##..', '#..#.', '#.#..', '.#...', '#.#.#', '#..#.', '.##.#'],
 '#': ['.#.#.', '#####', '.#.#.', '.#.#.', '.#.#.', '#####', '.#.#.'], '_': ['....', '....', '....', '....', '....', '....', '####'],
 '|': ['#', '#', '#', '#', '#', '#', '#'], '@': ['.###.', '#...#', '#.###', '#.#.#', '#.###', '#....', '.####'],
 '\u00a3': ['..##.', '.#..#', '.#...', '###..', '.#...', '.#...', '#####'], '\u20ac': ['..###', '.#...', '####.', '.#...', '####.', '.#...', '..###'],
 '\u00d7': ['.....', '#...#', '.#.#.', '..#..', '.#.#.', '#...#', '.....'], '~': ['.....', '.....', '.#..#', '#.##.', '.....', '.....', '.....'],
}
FACE, EDGE, SHADOW = (255, 255, 255, 255), (16, 20, 72, 255), (5, 8, 26, 210)

def font_pix():
    cells = {}
    for ch, rows in G.items():
        w, h = len(rows[0]), len(rows)
        im = Image.new("RGBA", (w + 3, 8 + 3), (0, 0, 0, 0)); px = im.load()
        on = [(x, y) for y in range(h) for x in range(w) if rows[y][x] == '#']
        for x, y in on:   # shadow (down-right), then the outline ring, then the face
            for dx in range(0, 3):
                for dy in range(0, 3):
                    if (dx, dy) != (0, 0) and px[x + dx, y + dy][3] == 0: px[x + dx, y + dy] = SHADOW
        for x, y in on:
            for dx in range(0, 3):
                for dy in range(0, 3):
                    px[x + dx, y + dy] = EDGE
        for x, y in on: px[x + 1, y + 1] = FACE
        cells[ord(ch)] = (im, w)
    W = 512; x = y = 0; rowh = 11; meta = {"line": 11, "space": 4, "pixel": 4, "glyphs": {}}
    pos = {}
    for cp, (im, w) in cells.items():
        if x + im.width > W: x = 0; y += rowh + 1
        pos[cp] = (x, y); x += im.width + 1
    H = y + rowh + 1
    sheet = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    for cp, (im, w) in cells.items():
        x, y = pos[cp]; sheet.paste(im, (x, y))
        meta["glyphs"][str(cp)] = [x, y, im.width, im.height, 0, w + 1]
    meta["sheet"] = [W, H]
    sheet.save(os.path.join(ROOT, "GameData", "UI", "font_pix.png"))
    json.dump(meta, open(os.path.join(ROOT, "GameData", "UI", "font_pix.json"), "w"))
    print("font_pix", len(cells), "glyphs", (W, H))

def font_gold():
    base = os.path.join(REN, "SUPERSTAR96_Type_Currency_66SVGs_gold")
    items = [(ord(c), find(base, f"Glyph_{c}.png")) for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"] + [(ord(str(d)), find(base, f"Digit_{d}.png")) for d in range(10)]
    TH = 84; S = TH / 256.0   # glyph cells span ~256 of the 280-px renders
    ims = []
    for cp, f in items:
        im = Image.open(f).convert("RGBA")
        im = im.crop((0, 12, im.width, 12 + 268))
        im = im.resize((max(1, round(im.width * S)), round(268 * S)), Image.LANCZOS)
        bb = im.getbbox(); ims.append((cp, im, bb))
    W = 1024; x = y = 0; rowh = ims[0][1].height; meta = {"line": rowh, "smooth": 1, "glyphs": {}}
    pos = {}
    for cp, im, bb in ims:
        if x + im.width > W: x = 0; y += rowh + 2
        pos[cp] = (x, y); x += im.width + 2
    H = y + rowh + 2
    sheet = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    for cp, im, bb in ims:
        x, y = pos[cp]; sheet.paste(im, (x, y))
        meta["glyphs"][str(cp)] = [x, y, im.width, im.height, bb[0], bb[2] - bb[0] - 4]
    meta["space"] = 26; meta["sheet"] = [W, H]
    sheet.save(os.path.join(ROOT, "GameData", "UI", "font_gold.png"))
    json.dump(meta, open(os.path.join(ROOT, "GameData", "UI", "font_gold.json"), "w"))
    print("font_gold", len(ims), (W, H))

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for dst, (base, f) in COPY.items(): shutil.copyfile(find(base, f), os.path.join(OUT, dst + ".png"))
    tmp = tempfile.mkdtemp(prefix="pf_kit_")
    bad = [n for n, s in STRIP.items() if not render_stripped(n, s, tmp)]
    if bad: print("render failed:", bad)
    crops()
    # the selected button without its baked arrow (the menus draw their own bouncing pointer; a 9-slice would repeat it)
    b = Image.open(os.path.join(OUT, "btn_selected.png")).convert("RGBA")
    b.paste(b.crop((120, 0, 190, b.height)), (20, 0)); b.paste(b.crop((120, 0, 190, b.height)), (60, 0))
    b.save(os.path.join(OUT, "btn_selected.png"))
    kit = {}
    for n, v in NINE.items():
        p = os.path.join(OUT, n + ".png")
        if os.path.exists(p): kit[n] = dict(v, size=list(Image.open(p).size))
    json.dump(kit, open(os.path.join(OUT, "kit.json"), "w"), indent=1)
    font_pix(); font_gold()
    print(len(os.listdir(OUT)), "files in GameData/UI/nov28")
