import unreal
out = open('C:/dev/ios/inspect_wyrm_mat.txt', 'w')
for n in ('M_DuneWyrm_Body', 'M_DuneWyrm_Head'):
    m = unreal.load_asset('/Game/Story/DuneWyrm/dune_wyrm_v6/Materials/' + n)
    out.write('== %s parent %s\n' % (n, m.get_editor_property('parent')))
    for p in m.get_editor_property('texture_parameter_values'): out.write('tex %s = %s\n' % (p.parameter_info.name, p.parameter_value))
    for p in m.get_editor_property('vector_parameter_values'): out.write('vec %s = %s\n' % (p.parameter_info.name, p.parameter_value))
    for p in m.get_editor_property('scalar_parameter_values'): out.write('sca %s = %s\n' % (p.parameter_info.name, p.parameter_value))
    par = m.get_editor_property('parent')
    try:
        out.write('parent tex params: %s\n' % unreal.MaterialEditingLibrary.get_texture_parameter_names(par))
        out.write('parent vec params: %s\n' % unreal.MaterialEditingLibrary.get_vector_parameter_names(par))
    except Exception as e: out.write('err %s\n' % e)
out.close()
