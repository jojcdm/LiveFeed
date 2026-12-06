# LIVE FEED - clears the GameMode Override on the default map so the project default (LFGameMode) is used.
import unreal

MAP = "/Game/FirstPerson/Lvl_FirstPerson"

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
if not world:
    unreal.log_error(f"LIVE FEED: could not load {MAP}")
else:
    ws = world.get_world_settings()
    before = ws.get_editor_property("default_game_mode")
    ws.set_editor_property("default_game_mode", None)
    ok = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
    unreal.log(f"LIVE FEED: {MAP} game mode override {before} -> None, saved={ok}")
