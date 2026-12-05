# Nov 26 b379 (Claude): reduce the stone face for iOS (LOD0 ~2%), no Nanite, 1024 textures
import unreal, time
log = open('C:/dev/ios/reduce_stoneface_log.txt', 'w')
def L(s): log.write(time.strftime('%H:%M:%S ') + str(s) + '\n'); log.flush()
P = '/Game/Story/Boulder/stone_face/StaticMeshes/SM_StoneFace'
m = unreal.load_asset(P); L('mesh %s' % m)
ESL = unreal.EditorStaticMeshLibrary
try: L('verts before %d' % ESL.get_number_verts(m, 0))
except Exception as e: L('verts err %s' % e)
try:
    ns = m.get_editor_property('nanite_settings'); ns.set_editor_property('enabled', False); m.set_editor_property('nanite_settings', ns); L('nanite off')
except Exception as e: L('nanite err %s' % e)
rs = unreal.MeshReductionSettings(); rs.set_editor_property('percent_triangles', 0.02); rs.set_editor_property('percent_vertices', 0.02)
ok = False
for fn in ('set_lod_reduction_settings',):
    try: ESL.set_lod_reduction_settings(m, 0, rs); ok = True; L('reduction via ESL')
    except Exception as e: L('ESL err %s' % e)
if not ok:
    try:
        sub = unreal.StaticMeshEditorSubsystem(); sub.set_lod_reduction_settings(m, 0, rs); L('reduction via new subsystem object')
    except Exception as e: L('sub err %s' % e)
try: L('verts after %d' % ESL.get_number_verts(m, 0))
except Exception as e: L('verts err %s' % e)
unreal.EditorAssetLibrary.save_loaded_asset(m)
for t in ('stone_face_3d_model_normal', 'stone_face_3d_model_basecolor', 'stone_face_3d_model_rm'):
    tex = unreal.load_asset('/Game/Story/Boulder/stone_face/Textures/' + t)
    if tex: tex.set_editor_property('max_texture_size', 1024); unreal.EditorAssetLibrary.save_loaded_asset(tex); L('tex 1024 ' + t)
b = m.get_bounding_box(); L('bounds %s %s' % (b.min, b.max))
L('DONE'); log.close()
