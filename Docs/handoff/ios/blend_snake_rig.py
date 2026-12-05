# Dec 4 b437 (Claude): run inside Blender - rigs the baked golden snake (assets_in\b437\lo\snake.glb) with a bone chain so the game can
# bend it along its body path every frame. Args: -- src.glb dst.glb
#  - spine: the mesh is welded by position (glTF seams), a geodesic distance from the head tip and from the tail tip gives every vertex a
#    0..1 place along the body; ring centroids at K+1 places = the joints (smoothed)
#  - bones B00 (tail) .. B19 (head), connected; MOUTH = a child of the head bone pointing out of the open mouth (the game aims it)
#  - weights: each vertex between the two nearest bones by its body place (the head rigid)
import bpy, sys, math, mathutils, heapq, json
import numpy as np
a = sys.argv[sys.argv.index('--') + 1:]
src, dst = a[0], a[1]
K = 20
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
ob = [o for o in bpy.context.scene.objects if o.type == 'MESH'][0]
bpy.context.view_layer.objects.active = ob; ob.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
me = ob.data
V = np.array([v.co[:] for v in me.vertices]); n = len(V)
q = np.round(V / 1e-5).astype(np.int64)
u, inv = np.unique(q, axis=0, return_inverse=True); inv = inv.ravel(); m = len(u)
Vw = np.zeros((m, 3)); np.add.at(Vw, inv, V); Vw /= np.bincount(inv)[:, None]
adj = [[] for _ in range(m)]
for p in me.polygons:
    ids = [inv[i] for i in p.vertices]
    for i in range(len(ids)):
        x, y = ids[i], ids[(i + 1) % len(ids)]
        if x == y: continue
        w = float(np.linalg.norm(Vw[x] - Vw[y])); adj[x].append((y, w)); adj[y].append((x, w))
def dij(s):
    D = np.full(m, np.inf); D[s] = 0.0; h = [(0.0, s)]
    while h:
        d, x = heapq.heappop(h)
        if d > D[x]: continue
        for y, w in adj[x]:
            nd = d + w
            if nd < D[y]: D[y] = nd; heapq.heappush(h, (nd, y))
    return D
c = Vw.mean(0)
D0 = dij(int(np.argmax(np.linalg.norm(Vw - c, axis=1))))
e1 = int(np.argmax(np.where(np.isfinite(D0), D0, -1))); D1 = dij(e1)
e2 = int(np.argmax(np.where(np.isfinite(D1), D1, -1))); D2 = dij(e2)
# the head is the raised end (Blender z up)
if Vw[e1][2] < Vw[e2][2]: e1, e2, D1, D2 = e2, e1, D2, D1
s = D2 / (D1 + D2)            # 0 = tail tip, 1 = head tip
s[~np.isfinite(s)] = 0.0
print('SNAKE welded verts', m, 'head tip', Vw[e1].round(3), 'tail tip', Vw[e2].round(3))
P = []
for k in range(K + 1):
    lo, hi = max(0.0, (k - 0.5) / K), min(1.0, (k + 0.5) / K)
    mk = (s >= lo) & (s <= hi)
    P.append(Vw[mk].mean(0) if mk.any() else (P[-1] if P else Vw[e2]))
P = np.array(P)
for it in range(2):  # smooth the inner joints (ring centroids wobble)
    Q = P.copy(); Q[1:-1] = 0.25 * P[:-2] + 0.5 * P[1:-1] + 0.25 * P[2:]; P = Q
# the mouth: the dark-red interior of the open mouth (baked colour) -> its centre and the direction out of it
img = None
for mt in me.materials:
    if mt and mt.use_nodes:
        for nd in mt.node_tree.nodes:
            if nd.type == 'TEX_IMAGE' and nd.image: img = nd.image
mouth_c = P[-1]; mouth_d = mathutils.Vector((0, -1, 0))
if img is not None and me.uv_layers:
    W, H = img.size; px = np.array(img.pixels[:]).reshape(H, W, 4)
    uvl = me.uv_layers.active.data
    red = []; fang = []
    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            if s[inv[vi]] < 0.82: continue
            uv = uvl[li].uv; x = min(W - 1, max(0, int(uv.x * W))); y = min(H - 1, max(0, int(uv.y * H)))
            r, g, b = px[y, x, :3]
            if r > 0.7 and g < 0.45 and b < 0.3: red.append(V[vi])
            if min(r, g, b) > 0.85: fang.append(V[vi])
    if red:
        mouth_c = np.mean(red, axis=0)
        if fang: mouth_d = mathutils.Vector(np.mean(fang, axis=0) - mouth_c).normalized()
print('SNAKE mouth', np.round(mouth_c, 3), 'dir', tuple(round(t, 3) for t in mouth_d), 'red', len(red) if img is not None else -1)
# armature
arm = bpy.data.armatures.new('SnakeRig'); ao = bpy.data.objects.new('SnakeRig', arm); bpy.context.collection.objects.link(ao)
bpy.context.view_layer.objects.active = ao; bpy.ops.object.mode_set(mode='EDIT')
prev = None; names = []
for k in range(K):
    b = arm.edit_bones.new('B%02d' % k); b.head = mathutils.Vector(P[k]); b.tail = mathutils.Vector(P[k + 1])
    if (b.tail - b.head).length < 1e-4: b.tail = b.head + mathutils.Vector((0, 0, 0.002))
    if prev: b.parent = prev; b.use_connect = True
    prev = b; names.append(b.name)
mb = arm.edit_bones.new('MOUTH'); mb.head = mathutils.Vector(mouth_c); mb.tail = mb.head + mouth_d * 0.08; mb.parent = prev; mb.use_connect = False
bpy.ops.object.mode_set(mode='OBJECT')
# weights
for nm in names: ob.vertex_groups.new(name=nm)
VG = [ob.vertex_groups[nm] for nm in names]
for vi in range(n):
    sv = s[inv[vi]]
    if sv >= 1.0 - 1.4 / K: VG[K - 1].add([vi], 1.0, 'REPLACE'); continue   # the head stays rigid
    f = min(max(sv * K - 0.5, 0.0), K - 1.0); i0 = int(math.floor(f)); i1 = min(K - 1, i0 + 1); w1 = f - i0
    VG[i0].add([vi], 1.0 - w1, 'REPLACE')
    if w1 > 1e-3 and i1 != i0: VG[i1].add([vi], w1, 'REPLACE')
mod = ob.modifiers.new('Armature', 'ARMATURE'); mod.object = ao
ob.parent = ao
bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); ao.select_set(True); bpy.context.view_layer.objects.active = ao
info = {'joints': P.round(4).tolist(), 'mouth': np.round(mouth_c, 4).tolist(), 'mouth_dir': list(mouth_d), 'length': float(sum(np.linalg.norm(P[i + 1] - P[i]) for i in range(K)))}
open(dst.replace('.glb', '_rig.json'), 'w').write(json.dumps(info, indent=1))
print('SNAKE rig length %.3f' % info['length'])
bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', use_selection=True, export_skins=True, export_animations=False, export_yup=True)
print('SNAKE DONE', dst)
