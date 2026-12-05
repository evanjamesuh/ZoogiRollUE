import bpy
out=open(r'C:\dev\ios\blend_inspect.txt','w')
for o in bpy.data.objects:
    if o.type!='MESH': continue
    ms=[m.name for m in o.data.materials if m]
    if any('Purple' in m for m in ms):
        bb=[o.matrix_world @ __import__('mathutils').Vector(b) for b in o.bound_box]
        mn=[min(v[i] for v in bb) for i in range(3)]; mx=[max(v[i] for v in bb) for i in range(3)]
        sz=[mx[i]-mn[i] for i in range(3)]
        if max(sz)>3: out.write('%s %s size %s min %s\n'%(o.name, ms, [round(x,1) for x in sz],[round(x,1) for x in mn]))
out.close()
