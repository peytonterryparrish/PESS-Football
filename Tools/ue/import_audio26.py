"""Imports ArtWork/audio26/*.wav into /Game/PF/Audio (v0.26). Run with Tools/ue/run_py.sh."""
import os, unreal
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "ArtWork", "audio26")
tasks = []
for f in sorted(os.listdir(SRC)):
    if not f.endswith(".wav"): continue
    t = unreal.AssetImportTask(); t.filename = os.path.join(SRC, f); t.destination_path = "/Game/PF/Audio"; t.automated = True; t.replace_existing = True; t.save = True; tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
miss = [t.filename for t in tasks if not unreal.load_asset("/Game/PF/Audio/" + os.path.basename(t.filename)[:-4])]
unreal.log("[PF] audio26 imported %d, missing %d %s" % (len(tasks), len(miss), miss))
