# Dec 4 b437 (Claude): run inside Blender - a 2M-tri Tripo export -> a clean low mesh (TRIS) with its colour BAKED onto a fresh unwrap (TEX px).
# Keeps the model's own orientation; moves it so it stands on z=0, centred in x/y. Args: -- src.glb dst.glb tris tex
import bpy, sys, math, mathutils, bmesh
a = sys.argv[sys.argv.index('--') + 1:]
src, dst = a[0], a[1]; TRIS = int(a[2]) if len(a) > 2 else 60000; S = int(a[3]) if len(a) > 3 else 2048
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
ms = [o for o in bpy.context.scene.objects if o.type == 'MESH']
bpy.ops.object.select_all(action='DESELECT')
for o in ms: o.select_set(True)
bpy.context.view_layer.objects.active = ms[0]
if len(ms) > 1: bpy.ops.object.join()
hi = bpy.context.view_layer.objects.active
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
print('TRIPO hi tris', len(hi.data.polygons))
lo = hi.copy(); lo.data = hi.data.copy(); lo.name = 'Lo'; bpy.context.collection.objects.link(lo)
bpy.ops.object.select_all(action='DESELECT'); lo.select_set(True); bpy.context.view_layer.objects.active = lo
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=0.0005); bpy.ops.object.mode_set(mode='OBJECT')
for it in range(6):
    n = len(lo.data.polygons)
    if n <= TRIS * 1.08: break
    m = lo.modifiers.new('dec', 'DECIMATE'); m.ratio = max(0.02, float(TRIS) / n); m.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier=m.name)
bm = bmesh.new(); bm.from_mesh(lo.data)
seen = set(); kill = []
for f in bm.faces:
    if f.index in seen: continue
    stack = [f]; isl = []; seen.add(f.index)
    while stack:
        x = stack.pop(); isl.append(x)
        for e in x.edges:
            for y in e.link_faces:
                if y.index not in seen: seen.add(y.index); stack.append(y)
    if len(isl) < 200: kill.extend(isl)
bmesh.ops.delete(bm, geom=list(set(kill)), context='FACES')
bm.to_mesh(lo.data); bm.free()
print('TRIPO lo tris', len(lo.data.polygons))
while len(lo.data.uv_layers): lo.data.uv_layers.remove(lo.data.uv_layers[0])
lo.data.uv_layers.new(name='UVMap')
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.002)
bpy.ops.object.mode_set(mode='OBJECT')
base = bpy.data.images.new(lo.name + '_base', S, S)
mat = bpy.data.materials.new('TripoBaked'); mat.use_nodes = True
nt = mat.node_tree; bsdf = nt.nodes.get('Principled BSDF')
tb = nt.nodes.new('ShaderNodeTexImage'); tb.image = base
lo.data.materials.clear(); lo.data.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 4
sc.render.bake.use_selected_to_active = True; sc.render.bake.cage_extrusion = 0.02; sc.render.bake.max_ray_distance = 0.05; sc.render.bake.margin = 8
bpy.ops.object.select_all(action='DESELECT'); hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active = lo
nt.nodes.active = tb
sc.render.bake.use_pass_direct = False; sc.render.bake.use_pass_indirect = False; sc.render.bake.use_pass_color = True
bpy.ops.object.bake(type='DIFFUSE', pass_filter={'COLOR'})
print('TRIPO baked colour')
nt.links.new(tb.outputs['Color'], bsdf.inputs['Base Color'])
bsdf.inputs['Roughness'].default_value = 0.6; bsdf.inputs['Metallic'].default_value = 0.0
base.pack()
bpy.data.objects.remove(hi, do_unlink=True)
vs = [lo.matrix_world @ v.co for v in lo.data.vertices]
mn = mathutils.Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs))); mx = mathutils.Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs)))
c = mathutils.Vector(((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, mn.z))
bpy.ops.object.select_all(action='DESELECT'); lo.select_set(True); bpy.context.view_layer.objects.active = lo
lo.location -= c; bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
print('TRIPO bounds', tuple(round(t, 3) for t in (mx - mn)))
bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', export_image_format='AUTO', use_selection=True)
print('TRIPO DONE', dst)
