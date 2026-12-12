# LIVE FEED - make "no collision" survive saving a map. set_collision_enabled(NO_COLLISION) alone is undone on load, because
# a static mesh component takes its mesh's own collision again: the sky dome came back as a solid ball round the whole
# motel and no player could spawn (2026-12-12). Call hold(actors) just before saving.
import unreal


def hold(actors):
    n = 0
    for a in actors.get_all_level_actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION:
                try:
                    c.set_editor_property("use_default_collision", False)
                except Exception:
                    pass   # not exposed to Python in this engine version: the profile alone does it
                c.set_collision_profile_name("NoCollision")
                n += 1
    unreal.log(f"LIVE FEED: no collision held on {n} parts")
