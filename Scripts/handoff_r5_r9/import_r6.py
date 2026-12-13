"""Run inside LiveFeed's editor or verification commandlet, from a private backup directory."""
import unreal as u
import os,json,uuid
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/"R6Reviews"/os.environ["LF_RUN"]
data=json.loads((root/"meshes/meshes.json").read_text())
dst="/Game/LiveFeed/Motel/Room205"
mat={"PlasticWhite":"PlasticWhite","Posters":"PaperPosters","Wallpaper":"Drywall_Wallpaper","Panel":"WoodPanel","BathTile":"BathTile","BathPaint":"DrywallBathPaint","Porcelain":"Porcelain"}
e=u.EditorAssetLibrary
def check(ok,msg):
    if not ok: raise RuntimeError(msg)
def verify(mesh,name):
    box=mesh.get_bounding_box()
    span=box.max-box.min
    check(all(abs(a-b)<(0.08 if name.endswith(("Notice","NoSmoking")) else 1) for a,b in zip((span.x,span.y,span.z),data[name]["span"])),name+" bounds mismatch "+str(span))
    slots=[mesh.get_material(i) for i,_ in enumerate(mesh.get_editor_property("static_materials"))]
    check(all(x and "/LF_R6_Stage_" not in x.get_path_name() for x in slots),name+" invalid reference")
    check(all(materials[k] in slots for k in data[name]["slots"]),name+" material mismatch")
    u.log("LIVE FEED: verified "+name+" "+str(span))
materials={k:e.load_asset(dst+"/Mat/MI_R205_"+v) for k,v in mat.items()}
targets={n:e.load_asset(dst+"/Mesh/"+n) for n in data}
check(all(materials.values()) and all(isinstance(x,u.StaticMesh) for x in targets.values()),"Room assets missing")
def stage(name):
    path=temp+"/"+name
    task=u.AssetImportTask()
    for key,val in dict(filename=str(root/"meshes"/(name+".glb")),destination_path=path,destination_name=name,automated=True,save=False,replace_existing=False).items():
        task.set_editor_property(key,val)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    meshes=[x for x in map(e.load_asset,e.list_assets(path,recursive=True)) if isinstance(x,u.StaticMesh)]
    check(len(meshes)==1,"Expected one mesh for "+name)
    src=meshes[0]
    for i,s in enumerate(src.get_editor_property("static_materials")):
        slot=str(s.material_slot_name).lower()
        matches=[k for k in data[name]["slots"] if k.lower() in slot]
        check(len(matches)==1,"Unexpected slot "+slot)
        src.set_material(i,materials[matches[0]])
    ns=src.get_editor_property("nanite_settings")
    ns.enabled=False
    src.set_editor_property("nanite_settings",ns)
    verify(src,name)
    return src

mode=os.environ["LF_MODE"]
if mode=="install":
    lib=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    check(callable(getattr(lib,"set_lod_from_static_mesh",None)),
          "R6 editor subsystem unavailable. Stopped before staging or writing any mesh.")
    u.log("LIVE FEED: R6 mesh editor ready")
    temp="/Game/LF_R6_Stage_"+uuid.uuid4().hex
    check(not e.does_directory_exist(temp),"Staging path busy")
    (root/"stage.txt").write_text(temp.split("/")[-1])
    def transfer_all():
        sources={name:stage(name) for name in data}
        for n,target in targets.items():
            verts=getattr(lib,"get_number_verts",None)
            before=verts(target,0) if callable(verts) else None
            check(lib.set_lod_from_static_mesh(target,0,sources[n],0,True)==0,"LOD transfer failed "+n)
            verify(target,n)
            if before and callable(verts):
                after=verts(target,0)
                u.log(f"LIVE FEED: {n} vertices {before} -> {after}")
                check(after>before,"Expected extra detail on "+n)
        for n,target in targets.items():
            check(e.save_loaded_asset(target,only_if_is_dirty=False),"Save failed "+n)
    transfer_all()  # release local references, let process shutdown dispose of transient imports
elif mode=="verify":
    for n,target in targets.items(): verify(target,n)
else: raise ValueError(mode)
u.log("LIVE FEED: R6 OK "+mode+" "+root.name)
