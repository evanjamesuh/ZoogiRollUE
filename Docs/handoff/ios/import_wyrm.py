# Dec 5 b440 (Claude): Grok's Dune Wyrm v6 (one watertight skeletal mesh, bones B00 tail..B19 neck, HEAD, JAW, CORE)
# assets_in\b440\dune_wyrm_v6.glb -> /Game/Story/DuneWyrm/SK_DuneWyrm (bent around the Arabian rim by ZoogiWyrmRing)
import unreal, os, time
LOG = 'C:/dev/ios/import_wyrm_log.txt'
log = open(LOG, 'w')
def L(s): log.write(time.strftime('%H:%M:%S ') + str(s) + '\n'); log.flush()
src = 'C:/dev/assets_in/b440/dune_wyrm_v6.glb'; DEST = '/Game/Story/DuneWyrm'
L('src %s %d bytes' % (src, os.path.getsize(src)))
t = unreal.AssetImportTask(); t.filename = src; t.destination_path = DEST; t.destination_name = 'SK_DuneWyrm'
t.automated = True; t.replace_existing = True; t.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
for p in t.imported_object_paths: L('imported ' + p)
reg = unreal.AssetRegistryHelpers.get_asset_registry()
for a in reg.get_assets_by_path(DEST, recursive=True):
    c = str(a.asset_class_path.asset_name); L('asset %s %s %s' % (c, a.package_name, a.asset_name))
    if c == 'Texture2D':
        tex = unreal.load_asset(str(a.package_name))
        if tex: tex.set_editor_property('max_texture_size', 2048); unreal.EditorAssetLibrary.save_loaded_asset(tex)
    if c == 'AnimSequence': L('  anim ' + str(a.package_name))
L('DONE'); log.close()
