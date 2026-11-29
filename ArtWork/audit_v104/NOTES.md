# v0.10.4 art fix: the 5 takes left off-style by the v0.10.3b pass

The v0.10.3b pass (`ArtWork/audit_v103b/STYLE.md`, "Still off") left 5 takes. All 5 are now replaced in `ArtWork/raw_12`. The originals are backed up in `orig/<body>/<dir>/<anim>/`, and every try is kept in `tries/`.

| Take | What was wrong | Fix | Sheet |
|---|---|---|---|
| N01 a150 corner_08 | The kept take had flat pale arms. The v0.10.3b redraw (`base_s301`) was on-style, but its raised free hand was a fist that read as a held ball (f03-f09), and the boot had a light patch at f11. | Started from the v0.10.3b redraw. Each fist box (f03-f09) and the f11 boot was redrawn with /inpaint-v3 as an open empty hand or a plain boot. Three seeds per box, picked by eye. | `ba_corner_08_a150.png`, `pick_c08.png` |
| N01 a150 corner_12 | Same as corner_08: pale arms in the kept take, and fists in the redraw (`base_s301_nb`) at f05-f08 and f10. A pink ball remnant sat at the boot at f12. | Same method: hand boxes on f05-f08 and f10, and the boot on f12, then `redkey_v103b.py fix`. | `ba_corner_12_a150.png`, `pick_c12.png` |
| N01 a030 corner_17 | The kept take had the old blotched a030 face, a light-grey patch by the hand (f01), a dark smudge on the knee (f02), and a pale lump at the waist where a ball had been painted out (f09/f10). | Took the on-style v0.10.3b redraw (`base_s303_nb`, motion kept) and inpainted its two tan balls at the boots (f11, f12) to boot and empty background. | `ba_corner_17_a030.png`, `pick_c17.png` |
| NK1 a030 gk_goalkick2 | The old frames had a pale blank face mask. Every earlier skeleton redraw (v0.10.3b s302, and s501-503 here) came out turned away (back view at f00). | Skeleton redraw (`fix_v104.py restyle`), with skeletons from the current take and painting from the repaired `rot12_a030`. PixelLab was given the direction word **"south"** instead of "south-east", plus "facing the viewer, his face visible". That kept him facing the camera at the start and in profile through the run-up, as in the old take. Picked s514 of 5 seeds (s511-515). 17 frames, same motion and dt. | `ba_gk_goalkick2_a030.png`, `z_gk2_r3_a030*.png` |
| NK1 a060 gk_goalkick2 | Red eye bar and white face patch (old a060 base face). | Same as a030. Picked s515 of 5 seeds. | `ba_gk_goalkick2_a060.png`, `z_gk2_r3_a060*.png` |

Before/after sheets (`ba_*.png`): row 1 is before, row 2 is after. Columns 0-2 are the references: the south idle (gk_ready for the keeper), the middle frame of the east take, and the base rotation.

No accepted frame has a drawn ball: the ballfix detector finds no light blobs on the corners, and the keeper's only blobs are his white gloves.

## Tools (new, `Tools/pixellab/`)

- `fix_v104.py`: `inpaint` boxes with seeds, `assemble` picked frames into a try, `restyle` (restyle_v103b, writing into audit_v104, with `PF_PLDIR` / `PF_DESC_EXTRA`), and `accept` (backs up to `orig/`, writes raw_12, and tags take.json `"restyle": "v0.10.4"`).
- `sheet_v104.py`: before/after sheets with the references. `zoom_v104.py`: frame zooms (`--grid`, `--frames`, `--cols`). `picksheet_v104.py`: seed comparison per inpaint box.
- Not used in the end: a per-frame face inpaint of the old keeper frames (`jobs_face_gk.json`, 4 seeds). It was stopped part way once the south-direction redraw proved better, and its partial results are in `frames/gk30_*`/`gk60_*`.

## Spend

PixelLab balance went from $178.58 before to $167.82 after, so **$10.75** in all. That covers 48 corner inpaints, 16 keeper skeleton redraws (2 calls each), and about 75 of the abandoned keeper face inpaints.

## Build

The full chain was run (`PF_RAW_BASE=raw_base_n build_base_atlas N01 NK1`, `build_anim_atlas N01 NK1`, `anim_hands`), followed by `anim_gate` for N01 and NK1. The log is in `build.log`.

- Atlases: N01 base 1920x2400 and anim 8064x4608; NK1 base 1920x864 and anim 4032x2592.
- `anim_gate`, N01 and NK1: 0 gate frames, 0 baked-ball frames, 0 loose-blob frames (`gate_N01.log`, `gate_NK1.log`).
