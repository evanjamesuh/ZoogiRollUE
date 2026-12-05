# Nov 22 b349 (Claude): imports the Buzzy coach VO (SourceArt/Audio/VO_Coach/Coach_*.wav) as /Game/Audio/VO/S_VO_Coach_* (ZoogiCoach).
import os
import unreal
SRC = os.path.join(unreal.Paths.project_dir(), "SourceArt", "Audio", "VO_Coach")
DEST = "/Game/Audio/VO"
tasks = []
for f in sorted(os.listdir(SRC)):
    if not (f.lower().endswith(".wav") and f.startswith("Coach_")): continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, f); t.destination_path = DEST; t.destination_name = "S_VO_" + os.path.splitext(f)[0]
    t.replace_existing = True; t.automated = True; t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
n = 0
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        if isinstance(a, unreal.SoundWave):
            a.set_editor_property("looping", False)
            unreal.EditorAssetLibrary.save_loaded_asset(a); n += 1
        unreal.log("[ZoogiCoach] %s -> %s" % (os.path.basename(t.filename), p))
unreal.log("[ZoogiCoach] import done: %d sound waves" % n)
