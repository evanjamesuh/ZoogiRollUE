# Dec 4 b437 (Claude): the ElevenLabs crumble sounds (assets_in\sfx_crumble -> SourceArt/Audio/Crumble) as /Game/Audio/Sounds/Crumble/SW_<Name>.
import os
import unreal
SRC = os.path.join(unreal.Paths.project_dir(), "SourceArt", "Audio", "Crumble")
DEST = "/Game/Audio/Sounds/Crumble"
tasks = []
for f in sorted(os.listdir(SRC)):
    if not f.lower().endswith(".wav"):
        continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, f); t.destination_path = DEST; t.destination_name = "SW_" + os.path.splitext(f)[0]
    t.replace_existing = True; t.automated = True; t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        unreal.log("[ZoogiCrumbleSFX] %s -> %s" % (os.path.basename(t.filename), p))
unreal.log("[ZoogiCrumbleSFX] import done: %d" % len(tasks))
