# Dec 4 b434 (Claude): a chain link + its gold material copied into /Game/Story/EdgeChain (always cooked) for the EDGE SAVE chain
import unreal, time
LOG = 'C:/dev/ios/dup_chain_log.txt'
log = open(LOG, 'w')
def L(s): log.write(time.strftime('%H:%M:%S ') + str(s) + '\n'); log.flush()
EAL = unreal.EditorAssetLibrary
src_m = '/Game/Voyager/Addons/Survival/Shared/Chain/Meshes/SM_Torus'; src_mat = '/Game/Voyager/Addons/Survival/Shared/Chain/Materials/M_Chain'
dm = '/Game/Story/EdgeChain/SM_ChainLink'; dmat = '/Game/Story/EdgeChain/M_ChainGold'
for s, d in ((src_m, dm), (src_mat, dmat)):
    if not EAL.does_asset_exist(d):
        r = EAL.duplicate_asset(s, d); L('dup %s -> %s : %s' % (s, d, r))
    else: L('exists ' + d)
m = unreal.load_asset(dm); mat = unreal.load_asset(dmat)
if m and mat:
    m.set_material(0, mat); EAL.save_loaded_asset(m)
    b = m.get_bounding_box(); L('bounds min %s max %s' % (b.min, b.max)); L('materials %d' % len(m.static_materials))
EAL.save_loaded_asset(mat)
L('DONE'); log.close()
