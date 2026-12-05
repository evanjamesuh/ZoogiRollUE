# B411 (Claude, Nov 30): import Evan's new song as /Game/Audio/Music/Themes/S_Theme_Arena3 with Theme 1's settings
import unreal
src = r'C:\dev\ios\b411\S_Theme_Arena3.wav'
t = unreal.AssetImportTask(); t.filename = src; t.destination_path = '/Game/Audio/Music/Themes'; t.destination_name = 'S_Theme_Arena3'
t.replace_existing = True; t.automated = True; t.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
new = unreal.load_asset('/Game/Audio/Music/Themes/S_Theme_Arena3.S_Theme_Arena3')
old = unreal.load_asset('/Game/Audio/Music/Themes/S_Theme_Arena1.S_Theme_Arena1')
print('THEME3 imported', new)
for p in ('looping', 'sound_class_object', 'compression_quality', 'volume', 'loading_behavior', 'virtualization_mode', 'sound_group', 'is_streaming' ):
    try:
        v = old.get_editor_property(p); new.set_editor_property(p, v); print('THEME3 set', p, v)
    except Exception as e: print('THEME3 skip', p, e)
unreal.EditorAssetLibrary.save_loaded_asset(new)
print('THEME3 saved duration', new.get_editor_property('duration'))
