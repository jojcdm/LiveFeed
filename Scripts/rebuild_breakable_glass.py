# LIVE FEED - rebuild only the glass that breaks (M_MotelGlass: the motel windows, M_CarWindow: side and rear car windows) from
# create_motel_assets.py, leaving every other motel asset untouched. Run: Scripts/lf_tool.sh py Scripts/rebuild_breakable_glass.py
import os
import unreal

p = os.path.join(unreal.Paths.project_dir(), "Scripts", "create_motel_assets.py")
src = open(p, encoding="utf-8").read()
ns = {"__name__": "create_motel_assets_defs"}
exec(compile(src[:src.index("\nimport_textures()")], p, "exec"), ns)
ns["build_glass"]()
ns["build_car_window"]()
unreal.log("LIVE FEED: breakable glass rebuilt")
