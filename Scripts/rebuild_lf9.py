# LIVE FEED - rebuild only M_LF9 (the pistol's material) from create_range_assets.py; with LF9_MESH=1 also re-import the
# mesh (import_lf9.py) and its support-hand socket. Run: Scripts/lf_tool.sh py Scripts/rebuild_lf9.py [LF9_MESH=1]
import os
import unreal

D = os.path.join(unreal.Paths.project_dir(), "Scripts")
src = open(os.path.join(D, "create_range_assets.py"), encoding="utf-8").read()
cut = src.index("\nfolder(RANGE)")
ns = {"__name__": "defs"}
exec(compile(src[:cut], "create_range_assets.py", "exec"), ns)
ns["build_lf9_material"]()
if os.environ.get("LF9_MESH"):
    for f in ("import_lf9.py", "add_lf9_support_socket.py"):
        exec(compile(open(os.path.join(D, f), encoding="utf-8").read(), f, "exec"), {"__name__": "__main__"})
unreal.log("LIVE FEED: LF-9 rebuilt")
