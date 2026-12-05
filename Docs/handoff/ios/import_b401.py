# Nov 29 (Claude) B401: Vex + titan-core ball wraps -> /Game/Zoogis/Balls/Faces ; Evan's blue stone giant -> /Game/Story/CourtTitan/SM_CourtTitan
import unreal, os, glob, time
LOG = open('C:/dev/ios/import_b401_log.txt', 'w')
def L(s): LOG.write(time.strftime('%H:%M:%S ') + str(s) + '\n'); LOG.flush()
AT = unreal.AssetToolsHelpers.get_asset_tools(); EAL = unreal.EditorAssetLibrary
DIR = "/Game/Zoogis/Balls/Faces"; tasks = []
for p in sorted(glob.glob(r"C:\dev\art\tripo401\wraps\T_BallX_*.png")):
    t = unreal.AssetImportTask(); t.filename = p; t.destination_path = DIR; t.destination_name = os.path.splitext(os.path.basename(p))[0]; t.automated = True; t.replace_existing = True; t.save = False
    tasks.append(t)
AT.import_asset_tasks(tasks); n = 0
for t in tasks:
    tex = unreal.load_asset(DIR + "/" + t.destination_name)
    if not tex: L("import failed " + t.destination_name); continue
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT); tex.set_editor_property("srgb", True)
    tex.set_editor_property("max_texture_size", 1024)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP); tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    EAL.save_loaded_asset(tex); n += 1
L("wraps imported %d" % n)
src = 'C:/dev/assets_in/courttitan_lo/court_titan.glb'
if os.path.exists(src):
    t = unreal.AssetImportTask(); t.filename = src; t.destination_path = '/Game/Story/CourtTitan'; t.destination_name = 'SM_CourtTitan'; t.automated = True; t.replace_existing = True; t.save = True
    AT.import_asset_tasks([t])
    for p in t.imported_object_paths: L('imported ' + p)
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for a in reg.get_assets_by_path('/Game/Story/CourtTitan', recursive=True):
        c = str(a.asset_class_path.asset_name); L('asset %s %s %s' % (c, a.package_name, a.asset_name))
        if c == 'Texture2D':
            tex = unreal.load_asset(str(a.package_name))
            if tex:
                tex.set_editor_property('max_texture_size', 1024)
                if 'ormal' not in str(a.asset_name): tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT); tex.set_editor_property("srgb", True)
                EAL.save_loaded_asset(tex)
        if c == 'StaticMesh':
            m = unreal.load_asset(str(a.package_name))
            try: ns = m.get_editor_property('nanite_settings'); ns.enabled = False; m.set_editor_property('nanite_settings', ns)
            except Exception as e: L('nanite ' + str(e))
            EAL.save_loaded_asset(m)
else: L('NO giant glb')
L('DONE'); LOG.close()
