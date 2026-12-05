# Dec 3 b433 (Claude): the Wood Shield stone face repainted in the lava titan look -> /Game/Story/MagmaRock/SM_MagmaRock (the minion boulder)
import unreal, glob, os, time
LOG = 'C:/dev/ios/import_magmarock_log.txt'
log = open(LOG, 'w')
def L(s): log.write(time.strftime('%H:%M:%S ') + str(s) + '\n'); log.flush()
src = sorted(glob.glob('C:/dev/assets_in/stoneface_magma/*.glb'), key=os.path.getmtime)[-1]
L('src ' + src + ' %d bytes' % os.path.getsize(src))
t = unreal.AssetImportTask(); t.filename = src; t.destination_path = '/Game/Story/MagmaRock'; t.destination_name = 'SM_MagmaRock'
t.automated = True; t.replace_existing = True; t.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
for p in t.imported_object_paths: L('imported ' + p)
reg = unreal.AssetRegistryHelpers.get_asset_registry()
sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
for a in reg.get_assets_by_path('/Game/Story/MagmaRock', recursive=True):
    c = str(a.asset_class_path.asset_name); L('asset %s %s %s' % (c, a.package_name, a.asset_name))
    if c == 'Texture2D':
        tex = unreal.load_asset(str(a.package_name))
        if tex: tex.set_editor_property('max_texture_size', 1024); unreal.EditorAssetLibrary.save_loaded_asset(tex)
    if c == 'StaticMesh':
        m = unreal.load_asset(str(a.package_name))
        try:
            ns = m.get_editor_property('nanite_settings'); ns.enabled = False; m.set_editor_property('nanite_settings', ns)
        except Exception as e: L('nanite ' + str(e))
        m.build_from_static_mesh_descriptions if False else None
        try:
            rs = unreal.MeshReductionSettings(); rs.set_editor_property('percent_triangles', 1.0); rs.set_editor_property('percent_vertices', 1.0)
            unreal.EditorStaticMeshLibrary.set_lod_reduction_settings(m, 0, rs); L('reduction reset 100%')
        except Exception as e: L('reset err %s' % e)
        unreal.EditorAssetLibrary.save_loaded_asset(m)
        if str(a.asset_name) != 'SM_MagmaRock': L('NOTE mesh name ' + str(a.asset_name))
L('DONE'); log.close()
