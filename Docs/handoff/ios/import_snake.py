# Dec 4 b437 (Claude): the rigged golden snake (assets_in\b437\rig\snake_rig.glb, Blender bone chain B00 tail .. B19 head + MOUTH)
# -> /Game/Story/GoldenSnake/SK_GoldenSnake (skeletal mesh, bent along the wyrm's path by ZoogiSnakeRig at run time)
import unreal, os, time
LOG = 'C:/dev/ios/import_snake_log.txt'
log = open(LOG, 'w')
def L(s): log.write(time.strftime('%H:%M:%S ') + str(s) + '\n'); log.flush()
src = 'C:/dev/assets_in/b437/rig/snake_rig.glb'; DEST = '/Game/Story/GoldenSnake'
L('src %s %d bytes' % (src, os.path.getsize(src)))
t = unreal.AssetImportTask(); t.filename = src; t.destination_path = DEST; t.destination_name = 'SK_GoldenSnake'
t.automated = True; t.replace_existing = True; t.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
for p in t.imported_object_paths: L('imported ' + p)
reg = unreal.AssetRegistryHelpers.get_asset_registry()
sk = None
for a in reg.get_assets_by_path(DEST, recursive=True):
    c = str(a.asset_class_path.asset_name); L('asset %s %s %s' % (c, a.package_name, a.asset_name))
    if c == 'Texture2D':
        tex = unreal.load_asset(str(a.package_name))
        if tex: tex.set_editor_property('max_texture_size', 2048); unreal.EditorAssetLibrary.save_loaded_asset(tex)
    if c == 'SkeletalMesh': sk = str(a.package_name)
if sk and not sk.endswith('/SK_GoldenSnake'):
    ok = unreal.EditorAssetLibrary.rename_asset(sk, DEST + '/SK_GoldenSnake'); L('renamed %s -> SK_GoldenSnake %s' % (sk, ok))
m = unreal.load_asset(DEST + '/SK_GoldenSnake')
L('skeletal ' + str(m))
if m:
    try:
        sk_ = m.get_editor_property('skeleton'); L('skeleton ' + str(sk_))
    except Exception as e: L('skel err %s' % e)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
L('DONE'); log.close()
