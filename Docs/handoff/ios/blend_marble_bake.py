# Nov 29 (Claude): run inside Blender - Evan's Tripo marble (2M tris) -> an equirect colour wrap baked onto a UV sphere,
# plus a front render and the UV of the front direction (-Y), for the in-game ball skins with expressions
import bpy, sys, math, json, os, mathutils
src, outdir, key = sys.argv[sys.argv.index('--') + 1:][:3]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
bpy.ops.object.select_all(action='DESELECT')
for o in meshes: o.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
if len(meshes) > 1: bpy.ops.object.join()
hi = bpy.context.view_layer.objects.active
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
xs = [v.co.x for v in hi.data.vertices]; ys = [v.co.y for v in hi.data.vertices]; zs = [v.co.z for v in hi.data.vertices]
r = ((max(xs) - min(xs)) + (max(ys) - min(ys))) / 4.0
c = mathutils.Vector(((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, min(zs) + r))
hi.data.transform(mathutils.Matrix.Translation(-c)); hi.data.transform(mathutils.Matrix.Scale(1.0 / r, 4))
hi.data.update()
print('MARBLE', key, 'tris', len(hi.data.polygons), 'r', r, 'top', (max(zs) - c.z) / r)
# low UV sphere (Blender's default UVs are equirect)
bpy.ops.mesh.primitive_uv_sphere_add(segments=128, ring_count=64, radius=1.0)
lo = bpy.context.active_object; lo.name = 'BakeSphere'
bpy.ops.object.shade_smooth()
# the UV of the front (-Y) and of +X, +Z for orientation
def uv_of(d):
    best = None; bd = 9
    uvl = lo.data.uv_layers.active.data
    for poly in lo.data.polygons:
        for li in poly.loop_indices:
            vi = lo.data.loops[li].vertex_index
            dd = (lo.data.vertices[vi].co.normalized() - d).length
            if dd < bd: bd = dd; best = tuple(uvl[li].uv)
    return best
info = {'key': key, 'front_-Y': uv_of(mathutils.Vector((0, -1, 0))), 'right_+X': uv_of(mathutils.Vector((1, 0, 0))), 'up_+Z': uv_of(mathutils.Vector((0, 0.05, 1)).normalized()), 'top_extent': (max(zs) - c.z) / r}
S = (2048, 1024)
img = bpy.data.images.new(key + '_base', S[0], S[1])
mat = bpy.data.materials.new('Bake'); mat.use_nodes = True
tn = mat.node_tree.nodes.new('ShaderNodeTexImage'); tn.image = img; mat.node_tree.nodes.active = tn
lo.data.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 1
b = sc.render.bake; b.use_selected_to_active = True; b.cage_extrusion = 0.9; b.max_ray_distance = 1.4; b.margin = 4
b.use_pass_direct = False; b.use_pass_indirect = False; b.use_pass_color = True
bpy.ops.object.select_all(action='DESELECT'); hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active = lo
bpy.ops.object.bake(type='DIFFUSE', pass_filter={'COLOR'})
img.filepath_raw = os.path.join(outdir, key + '_base.png'); img.file_format = 'PNG'; img.save()
print('MARBLE baked', key)
# front render of the source (camera on -Y looking +Y) for reference
lo.hide_render = True
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam')); sc.collection.objects.link(cam)
cam.location = (0, -4.5, 0.0); cam.rotation_euler = (math.radians(90), 0, 0); cam.data.lens = 70; sc.camera = cam
sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN')); sc.collection.objects.link(sun); sun.rotation_euler = (math.radians(50), 0, math.radians(-30)); sun.data.energy = 3
w = bpy.data.worlds.new('W'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[1].default_value = 1.0
sc.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE'
sc.render.resolution_x = 512; sc.render.resolution_y = 512
for nm, loc, rot in [('front', (0, -4.5, 0), (90, 0, 0)), ('right', (4.5, 0, 0), (90, 0, 90)), ('back', (0, 4.5, 0), (90, 0, 180))]:
    cam.location = loc; cam.rotation_euler = tuple(math.radians(a) for a in rot)
    sc.render.filepath = os.path.join(outdir, key + '_view_' + nm + '.png'); bpy.ops.render.render(write_still=True)
json.dump(info, open(os.path.join(outdir, key + '_info.json'), 'w'), indent=1)
print('MARBLE done', key, info)
