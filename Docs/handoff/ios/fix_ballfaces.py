# Nov 29 (Claude): report + force colour compression on every T_BallX texture
import unreal
EAL = unreal.EditorAssetLibrary
for p in EAL.list_assets("/Game/Zoogis/Balls/Faces", recursive=False):
    t = unreal.load_asset(p)
    if not isinstance(t, unreal.Texture2D): continue
    before = (str(t.get_editor_property("compression_settings")), t.get_editor_property("srgb"))
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    t.set_editor_property("srgb", True)
    t.set_editor_property("flip_green_channel", False)
    t.set_editor_property("never_stream", True)  # b401: the first face shown stayed blurry (mips never streamed in on the ball)
    EAL.save_loaded_asset(t, False)
    unreal.log("BALLFIX %s before %s after %s" % (p.split('/')[-1], before, str(t.get_editor_property("compression_settings"))))
