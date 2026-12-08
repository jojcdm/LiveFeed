# LIVE FEED - rebuild only the gun-smoke and brass materials (M_GunSmoke, M_Brass) from create_range_assets.py, leaving every other range
# asset untouched. Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/rebuild_gun_smoke.py
import os
import unreal

src_path = os.path.join(unreal.Paths.project_dir(), "Scripts", "create_range_assets.py")
with open(src_path, encoding="utf-8") as f:
    src = f.read()
# Everything above the build calls at the bottom (they start at the first folder() call).
defs = src[:src.index("\nfolder(RANGE)")]
ns = {"__name__": "create_range_assets_defs"}
exec(compile(defs, src_path, "exec"), ns)
ns["folder"](ns["WEAPON"])
ns["build_smoke"]()
ns["build_brass"]()
unreal.log("RANGEASSETS: gun smoke rebuilt")
