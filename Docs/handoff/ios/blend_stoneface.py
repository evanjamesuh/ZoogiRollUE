# Nov 26 b379 (Claude): run inside Blender - decimate Evan's 2M-tri Tripo stone face to ~24k tris, 1024 textures, GLB out
import bpy, sys
src, dst = sys.argv[sys.argv.index('--') + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
tot = sum(len(o.data.polygons) for o in meshes)
print('STONE tris before', tot)
for o in meshes:
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=0.0005); bpy.ops.object.mode_set(mode='OBJECT')
    for it in range(6):
        n = len(o.data.polygons)
        print('STONE pass', it, n)
        if n <= 160000: break
        m = o.modifiers.new('dec', 'DECIMATE'); m.ratio = max(0.02, 150000.0 / n); m.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=m.name)
print('STONE tris after', sum(len(o.data.polygons) for o in meshes))
# b379: find the face (the stone brows / nose stick out furthest from the centre) and turn it to +X; origin at the centre
import mathutils
o = meshes[0]
for x in meshes[1:]:
    pass
bpy.ops.object.select_all(action='DESELECT')
for x in meshes: x.select_set(True)
bpy.context.view_layer.objects.active = o
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
vs = [o.matrix_world @ v.co for x in meshes for v in x.data.vertices] if len(meshes) == 1 else [x.matrix_world @ v.co for x in meshes for v in x.data.vertices]
lo = mathutils.Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs))); hi = mathutils.Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs)))
c = (lo + hi) / 2
rs = sorted(((v - c).length, i) for i, v in enumerate(vs))
top = [vs[i] - c for _, i in rs[-max(50, len(rs) // 30):]]
fd = sum(top, mathutils.Vector()) / len(top); fd.z = 0
import math
ang = math.atan2(fd.y, fd.x)
print('STONE face dir', tuple(round(t, 3) for t in fd), 'yaw', round(math.degrees(ang), 1))
for x in meshes:
    x.location -= c
bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
for x in meshes:
    x.rotation_euler = (0, 0, -ang)
bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
for im in bpy.data.images:
    if im.size[0] > 1024: im.scale(1024, 1024)
bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', export_image_format='JPEG')
print('STONE DONE')
