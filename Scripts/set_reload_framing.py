# LIVE FEED - the reload's place in the chest lens (R0-22): the gun comes up so the magwell, the support hand and the
# fresh magazine are in frame. DA_Bodycam stores these, so the header defaults alone change nothing.
# Run: Scripts/lf_tool.sh py Scripts/set_reload_framing.py
import unreal

da = unreal.EditorAssetLibrary.load_asset("/Game/LiveFeed/Bodycam/DA_Bodycam")
da.set_editor_property("reload_grip", unreal.Vector(47.0, 7.0, -14.5))
da.set_editor_property("reload_rotation", unreal.Rotator(roll=-30.0, pitch=22.0, yaw=-16.0))
unreal.EditorAssetLibrary.save_loaded_asset(da)
unreal.log(f"LIVE FEED: reload grip {da.get_editor_property('reload_grip')} rotation {da.get_editor_property('reload_rotation')}")
