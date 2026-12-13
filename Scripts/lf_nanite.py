# LIVE FEED - every opaque material worn by a Nanite mesh must carry the "used with Nanite" flag. The game can't set it by itself: one slot
# without it drops the WHOLE mesh to its coarse stand-in (round 2: torn car trim, polygonal wheel arches, lamp arms that vanished, wavy
# steps; the log said "missing usage flag Nanite"). Run after any script that makes materials or maps:
#   Scripts/lf_tool.sh py Scripts/lf_nanite.py
import unreal

EAL = unreal.EditorAssetLibrary


def flag(maps=("/Game/LiveFeed/Maps/Lvl_Motel_Slice", "/Game/LiveFeed/Maps/Lvl_Range")):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    done = []
    for mp in maps:
        les.load_level(mp)
        bases = {}
        for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
            for c in a.get_components_by_class(unreal.StaticMeshComponent):
                sm = c.get_editor_property("static_mesh")
                if sm and sm.get_editor_property("nanite_settings").enabled:
                    for m in c.get_materials():
                        b = m.get_base_material() if m else None
                        if b:
                            bases[b.get_path_name()] = b
        for p, b in bases.items():
            if p.startswith("/Game/") and not b.get_editor_property("used_with_nanite") and b.get_editor_property("blend_mode") in (unreal.BlendMode.BLEND_OPAQUE, unreal.BlendMode.BLEND_MASKED):
                b.set_editor_property("used_with_nanite", True)
                unreal.MaterialEditingLibrary.recompile_material(b)
                EAL.save_loaded_asset(b, only_if_is_dirty=False)
                done.append(b.get_name())
    unreal.log(f"LIVE FEED: Nanite flag set on {len(done)}: {' '.join(done)}")


if __name__ == "__main__":
    flag()
