# LIVE FEED - rebuild only the duty uniform (M_Uniform, MI_Uniform_Navy) from create_range_assets.py, then the gloved
# MetaHuman uniform (create_glove_material.py, where it exists), leaving every other range asset untouched.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/rebuild_uniform.py
import os
import unreal

src_path = os.path.join(unreal.Paths.project_dir(), "Scripts", "create_range_assets.py")
with open(src_path, encoding="utf-8") as f:
    src = f.read()
defs = src[:src.index("\nfolder(RANGE)")]
ns = {"__name__": "create_range_assets_defs"}
exec(compile(defs, src_path, "exec"), ns)
ns["build_uniform"]()
unreal.log("RANGEASSETS: uniform rebuilt")
glove = os.path.join(unreal.Paths.project_dir(), "Scripts", "create_glove_material.py")
if os.path.exists(glove):   # gasp branch only
    with open(glove, encoding="utf-8") as f:
        exec(compile(f.read(), glove, "exec"), {"__name__": "__main__"})
