# LIVE FEED - bring the synthesised sounds (Scripts/synth_audio.py -> Import/Audio/<Folder>) into /Game/LiveFeed/Audio/<Folder>,
# routed to SM_BodycamMic. Beds loop and keep running while silent, so a crossfade never restarts them.
# Run: Scripts/lf_tool.sh py Scripts/import_synth_audio.py [SYNTH_ONLY=Shots,Steps]
import os
import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
EAL = unreal.EditorAssetLibrary
FOLDERS = [f for f in os.environ.get("SYNTH_ONLY", "Shots,Weapon,Steps,Body,Beds,Radio").split(",") if f]
mic = EAL.load_asset("/Game/LiveFeed/Audio/SM_BodycamMic")
tasks = []
for d in FOLDERS:
    for f in sorted(os.listdir(f"{ROOT}/Import/Audio/{d}")):
        t = unreal.AssetImportTask()
        for k, v in dict(filename=f"{ROOT}/Import/Audio/{d}/{f}", destination_path=f"/Game/LiveFeed/Audio/{d}",
                         destination_name=os.path.splitext(f)[0], replace_existing=True, automated=True, save=False).items():
            t.set_editor_property(k, v)
        tasks.append((d, t))
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t for _, t in tasks])
n = 0
for d, t in tasks:
    got = list(t.get_editor_property("imported_object_paths"))
    w = EAL.load_asset(got[0]) if got else None
    if not w:
        unreal.log_error(f"SYNTH: not imported: {t.get_editor_property('filename')}")
        continue
    w.set_editor_property("sound_submix_object", mic)
    if d == "Beds":
        w.set_editor_property("looping", True)
        w.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
    EAL.save_loaded_asset(w)
    n += 1
unreal.log(f"LIVE FEED: SYNTH imported {n} of {len(tasks)} sounds, mic submix {'ok' if mic else 'MISSING'}")
