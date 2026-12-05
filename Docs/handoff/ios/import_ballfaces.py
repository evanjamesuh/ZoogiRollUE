# Nov 29 (Claude): Evan's Tripo marbles + 12 faces -> /Game/Zoogis/Balls/Faces/T_BallX_<key>_<expr> (ball skin textures, 1024 max)
import unreal, os, glob
AT = unreal.AssetToolsHelpers.get_asset_tools(); EAL = unreal.EditorAssetLibrary
DIR = "/Game/Zoogis/Balls/Faces"; SRC = r"C:\dev\art\tripo\wraps"
n = 0
tasks = []
for p in sorted(glob.glob(os.path.join(SRC, "T_BallX_*.png"))):
    name = os.path.splitext(os.path.basename(p))[0]
    t = unreal.AssetImportTask(); t.filename = p; t.destination_path = DIR; t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = False
    tasks.append(t)
AT.import_asset_tasks(tasks)
for t in tasks:
    tex = unreal.load_asset(DIR + "/" + t.destination_name)
    if not tex: unreal.log_error("BALLFACES: import failed " + t.destination_name); continue
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT); tex.set_editor_property("srgb", True); # blue-heavy wraps were auto-detected as normal maps (BC5 drops blue)
     tex.set_editor_property("max_texture_size", 1024)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP); tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    EAL.save_loaded_asset(tex); n += 1
unreal.log("BALLFACES: imported %d" % n)
