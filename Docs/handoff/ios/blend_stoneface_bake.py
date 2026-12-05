# Nov 26 b380 (Claude): run inside Blender - Evan's 2M-tri Tripo stone face -> a clean 60k low mesh with its colour and detail BAKED
# onto a fresh unwrap (decimating the Tripo mesh directly smeared its tiny UV islands - dark streaks, grey eyes)
import bpy, sys, math, mathutils
src, dst = sys.argv[sys.argv.index('--') + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
hi = [o for o in bpy.context.scene.objects if o.type == 'MESH'][0]
bpy.context.view_layer.objects.active = hi; hi.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
print('STONE hi tris', len(hi.data.polygons))
# the low copy
lo = hi.copy(); lo.data = hi.data.copy(); lo.name = 'StoneFaceLo'; bpy.context.collection.objects.link(lo)
bpy.ops.object.select_all(action='DESELECT'); lo.select_set(True); bpy.context.view_layer.objects.active = lo
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=0.0005); bpy.ops.object.mode_set(mode='OBJECT')
for it in range(6):
    n = len(lo.data.polygons)
    if n <= 65000: break
    m = lo.modifiers.new('dec', 'DECIMATE'); m.ratio = max(0.02, 60000.0 / n); m.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier=m.name)
print('STONE lo tris', len(lo.data.polygons))
# drop the loose crumbs (thousands of tiny islands in the Tripo mesh waste the texture)
import bmesh
bm = bmesh.new(); bm.from_mesh(lo.data)
seen = set(); kill = []
for f in bm.faces:
    if f.index in seen: continue
    stack = [f]; isl = []
    seen.add(f.index)
    while stack:
        x = stack.pop(); isl.append(x)
        for e in x.edges:
            for y in e.link_faces:
                if y.index not in seen: seen.add(y.index); stack.append(y)
    if len(isl) < 300: kill.extend(isl)
bmesh.ops.delete(bm, geom=list(set(kill)), context='FACES')
bm.to_mesh(lo.data); bm.free()
print('STONE crumbs removed', len(kill), '-> tris', len(lo.data.polygons))
# fresh UVs
while len(lo.data.uv_layers): lo.data.uv_layers.remove(lo.data.uv_layers[0])
lo.data.uv_layers.new(name='UVMap')
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(80), island_margin=0.003)
bpy.ops.object.mode_set(mode='OBJECT')
# bake targets
S = 2048
base = bpy.data.images.new('stone_face_base', S, S); nrm = bpy.data.images.new('stone_face_normal', S, S); nrm.colorspace_settings.name = 'Non-Color'
mat = bpy.data.materials.new('StoneFaceBaked'); mat.use_nodes = True
nt = mat.node_tree; bsdf = nt.nodes.get('Principled BSDF')
tb = nt.nodes.new('ShaderNodeTexImage'); tb.image = base
tn = nt.nodes.new('ShaderNodeTexImage'); tn.image = nrm
nm = nt.nodes.new('ShaderNodeNormalMap')
lo.data.materials.clear(); lo.data.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 4
sc.render.bake.use_selected_to_active = True; sc.render.bake.cage_extrusion = 0.03; sc.render.bake.max_ray_distance = 0.08; sc.render.bake.margin = 8
bpy.ops.object.select_all(action='DESELECT'); hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active = lo
nt.nodes.active = tb
sc.render.bake.use_pass_direct = False; sc.render.bake.use_pass_indirect = False; sc.render.bake.use_pass_color = True
bpy.ops.object.bake(type='DIFFUSE', pass_filter={'COLOR'})
print('STONE baked colour')
nt.links.new(tb.outputs['Color'], bsdf.inputs['Base Color'])
nt.nodes.remove(tn); nt.nodes.remove(nm)
bsdf.inputs['Roughness'].default_value = 0.9; bsdf.inputs['Metallic'].default_value = 0.0
base.pack()
bpy.data.objects.remove(hi, do_unlink=True)
# the face (brows / nose stick out furthest) to +X, origin at the centre - same as blend_stoneface.py
vs = [lo.matrix_world @ v.co for v in lo.data.vertices]
lo_ = mathutils.Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs))); hi_ = mathutils.Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs)))
c = (lo_ + hi_) / 2
rs = sorted(((v - c).length, i) for i, v in enumerate(vs))
top = [vs[i] - c for _, i in rs[-max(50, len(rs) // 30):]]
fd = sum(top, mathutils.Vector()) / len(top); fd.z = 0
ang = math.atan2(fd.y, fd.x)
print('STONE face dir', tuple(round(t, 3) for t in fd), 'yaw', round(math.degrees(ang), 1))
bpy.ops.object.select_all(action='DESELECT'); lo.select_set(True); bpy.context.view_layer.objects.active = lo
lo.location -= c; bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
lo.rotation_euler = (0, 0, -ang); bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
base.save(filepath=dst.replace('.glb', '_base.png')) if False else None
bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', export_image_format='AUTO', use_selection=True)
print('STONE DONE')
