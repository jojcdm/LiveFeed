# LIVE FEED - SKM_DutyUniform: creased long sleeves with cuffs, trousers and black duty boots for the officer.
# The geometry, skin weights and maps come from Import/Uniform/build_uniform_mesh.py (run it first, lf9 venv); this puts
# them on a copy of the MetaHuman officer's body mesh (same skeleton and reference pose) and makes the materials.
# ULFMetaHumanPoseComponent::SetUniform draws it over the body.
# Run: Scripts/lf_tool.sh py Scripts/create_uniform_mesh.py [UNIFORM_MATERIALS_ONLY=1]
import array
import json
import os

import unreal

MEL, EAL = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/LiveFeed/Bodycam/Uniform"
SRC = "/Game/MetaHumans/MH_Officer/Body/SKM_MH_Officer_BodyMesh"
B = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Import", "Uniform", "build")
EX = unreal


def log(s):
    unreal.log("LIVE FEED: uniform: " + s)


# ---- textures -------------------------------------------------------------------------------------------------
def texture(name, normal):
    t = unreal.AssetImportTask()
    for k, v in (("filename", os.path.join(B, name + ".png")), ("destination_path", DIR), ("destination_name", name),
                 ("automated", True), ("replace_existing", True), ("save", False)):
        t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    tex = EAL.load_asset(f"{DIR}/{name}")
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if normal else unreal.TextureCompressionSettings.TC_MASKS)
    EAL.save_loaded_asset(tex)
    return tex


# ---- materials ------------------------------------------------------------------------------------------------
HLSL_N = "float2 n = A.xy * Fold + D.xy * Weave; return normalize(float3(n, 1.0));"


def node(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, b, pin, out=""):
    if not MEL.connect_material_expressions(a, out, b, pin):
        raise RuntimeError(f"uniform material: pin {pin} not connected")


def scalar(mat, name, v, x, y):
    return node(mat, EX.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)


def vector(mat, name, v, x, y):
    return node(mat, EX.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*v, 1.0))


def sample(mat, name, tex, normal, uv, x, y):
    s = node(mat, EX.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name=name, texture=tex,
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(uv, s, "Coordinates" if "Coordinates" in [str(n) for n in MEL.get_material_expression_input_names(s)] else "UVs")
    return s


def custom(mat, code, pins, out, x, y, desc):
    c = node(mat, EX.MaterialExpressionCustom, x, y, code=code, description=desc, output_type=out)
    ins = []
    for n in pins:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    for n, src in pins.items():
        link(src, c, n)
    return c


def fresh(name):
    p = f"{DIR}/{name}"
    if EAL.does_asset_exist(p):
        mat = EAL.load_asset(p)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)
    return mat


def done(mat):
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
P = unreal.MaterialProperty


def cloth_material(name, n_tex, m_tex, twill, color, tu, tv):
    """Navy polyester-wool twill: baked folds, seams and stitching, weave in the normal, worn ridges, dark creases."""
    mat = fresh(name)
    uv = node(mat, EX.MaterialExpressionTextureCoordinate, -1200, 0)
    uvt = node(mat, EX.MaterialExpressionTextureCoordinate, -1200, 300, u_tiling=tu, v_tiling=tv)
    a, m, d = sample(mat, "Folds", n_tex, True, uv, -900, 0), sample(mat, "Mask", m_tex, False, uv, -900, 250), sample(mat, "Twill", twill, True, uvt, -900, 500)
    n = custom(mat, HLSL_N, {"A": a, "D": d, "Fold": scalar(mat, "FoldStrength", 0.55, -900, 750), "Weave": scalar(mat, "WeaveStrength", 0.7, -900, 820)}, F3, -500, 400, "Normal")
    MEL.connect_material_property(n, "", P.MP_NORMAL)
    col = custom(mat, "float w = saturate(0.5 + 0.9 * (T.x + T.y)); return C.rgb * lerp(0.6, 1.0, M.r) * (1.0 + 0.35 * M.g) * lerp(0.72, 1.28, w) + M.b * float3(0.05, 0.055, 0.068);",
                 {"C": vector(mat, "Color", color, -900, -200), "M": m, "T": d}, F3, -500, 0, "Colour")
    MEL.connect_material_property(col, "", P.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.93, -500, 200), "", P.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Specular", 0.2, -500, 260), "", P.MP_SPECULAR)
    MEL.connect_material_property(custom(mat, "return M.r;", {"M": m}, F1, -500, 320, "Cavity"), "", P.MP_AMBIENT_OCCLUSION)
    return done(mat)


def plain_material(name, color, rough, normal=None, strength=0.0):
    mat = fresh(name)
    MEL.connect_material_property(vector(mat, "Color", color, -400, 0), "", P.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", rough, -400, 200), "", P.MP_ROUGHNESS)
    if normal:
        s = sample(mat, "Grain", normal, True, node(mat, EX.MaterialExpressionTextureCoordinate, -1100, 400, u_tiling=2.0, v_tiling=2.0), -800, 400)
        MEL.connect_material_property(custom(mat, "return normalize(float3(A.xy * S, 1.0));", {"A": s, "S": scalar(mat, "GrainStrength", strength, -800, 650)}, F3, -400, 400, "Grain"), "", P.MP_NORMAL)
    return done(mat)


def materials():
    t = {n: texture(n, n.endswith("_N")) for n in ("T_DutySleeve_N", "T_DutySleeve_M", "T_DutyTrouser_N", "T_DutyTrouser_M", "T_DutyTwill_N", "T_DutyLeather_N")}
    navy = (0.026, 0.031, 0.046)
    return [cloth_material("M_DutySleeve", t["T_DutySleeve_N"], t["T_DutySleeve_M"], t["T_DutyTwill_N"], navy, 22.0, 34.0),
            cloth_material("M_DutyTrouser", t["T_DutyTrouser_N"], t["T_DutyTrouser_M"], t["T_DutyTwill_N"], (0.020, 0.023, 0.034), 32.0, 56.0),
            plain_material("M_DutyBoot", (0.014, 0.014, 0.015), 0.42, t["T_DutyLeather_N"], 0.45),
            plain_material("M_DutySole", (0.018, 0.018, 0.018), 0.8),
            plain_material("M_DutyLace", (0.012, 0.012, 0.013), 0.85)]


# ---- mesh -----------------------------------------------------------------------------------------------------
def rd(name, code):
    a = array.array(code)
    with open(os.path.join(B, f"uniform_{name}.bin"), "rb") as f:
        a.frombytes(f.read())
    return a


def mesh(mats):
    meta = json.load(open(os.path.join(B, "uniform.json")))
    x, n, uv, tri, mat, wb, ww = rd("x", "f"), rd("n", "f"), rd("uv", "f"), rd("tri", "i"), rd("mat", "i"), rd("wb", "i"), rd("ww", "f")
    path = f"{DIR}/SKM_DutyUniform"
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset(SRC, path)
    skm = EAL.load_asset(path)
    A, BW, E = unreal.GeometryScript_AssetUtils, unreal.GeometryScript_BoneWeights, unreal.GeometryScript_MeshEdits
    body = unreal.DynamicMesh()
    A.copy_mesh_from_skeletal_mesh(EAL.load_asset(SRC), body, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    dm = unreal.DynamicMesh()
    # One vertex per normal/uv: no welding needed. Slots are appended one after the other so material ids stay simple.
    order = []
    for slot in range(len(meta["slots"])):
        ids = [i for i in range(len(mat)) if mat[i] == slot]
        remap, verts = {}, []
        tris = []
        for i in ids:
            t = []
            for k in range(3):
                v = tri[3 * i + k]
                if v not in remap:
                    remap[v] = len(verts)
                    verts.append(v)
                t.append(remap[v])
            # The source is wound (b-a)x(c-a) outwards; Unreal's front faces are the other way round.
            tris.append(unreal.IntVector(t[0], t[2], t[1]))
        buf = unreal.GeometryScriptSimpleMeshBuffers()
        buf.set_editor_property("vertices", [unreal.Vector(*x[3 * v:3 * v + 3]) for v in verts])
        buf.set_editor_property("normals", [unreal.Vector(*n[3 * v:3 * v + 3]) for v in verts])
        buf.set_editor_property("uv0", [unreal.Vector2D(*uv[2 * v:2 * v + 2]) for v in verts])
        buf.set_editor_property("triangles", tris)
        E.append_buffers_to_mesh(dm, buf, slot)
        order += verts
    count = unreal.GeometryScript_MeshQueries.get_vertex_count(dm)
    if count != len(order):
        raise RuntimeError(f"uniform: {count} vertices in the mesh, {len(order)} sent")
    BW.copy_bones_from_mesh(body, dm)
    BW.mesh_create_bone_weights(dm, True)
    bone = []
    for b in meta["bones"]:
        r = BW.get_bone_index(dm, b)
        i = [v for v in (r if isinstance(r, tuple) else (r,)) if isinstance(v, int) and not isinstance(v, bool)][0]
        if i < 0:
            raise RuntimeError(f"uniform: no bone {b}")
        bone.append(i)
    for i, v in enumerate(order):
        w = [unreal.GeometryScriptBoneWeight(bone[wb[4 * v + k]], ww[4 * v + k]) for k in range(4) if ww[4 * v + k] > 0.004]
        BW.set_vertex_bone_weights(dm, i, w)
    o = unreal.GeometryScriptCopyMeshToAssetOptions()
    o.set_editor_property("enable_recompute_normals", False)
    o.set_editor_property("enable_recompute_tangents", True)
    o.set_editor_property("replace_materials", True)
    o.set_editor_property("new_materials", mats)
    o.set_editor_property("new_material_slot_names", meta["slots"])
    r = A.copy_mesh_to_skeletal_mesh(dm, skm, o, unreal.GeometryScriptMeshWriteLOD())
    log(f"copy result {r}")
    unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).remove_lo_ds(skm, [1, 2])   # those still hold the body
    skm.set_editor_property("post_process_anim_blueprint", None)
    EAL.save_loaded_asset(skm)
    log(f"saved {path}: {count} vertices, {len(mat)} triangles, LODs {unreal.EditorSkeletalMeshLibrary.get_lod_count(skm) if hasattr(unreal, 'EditorSkeletalMeshLibrary') else '?'}, "
        f"materials {[str(m.get_editor_property('material_slot_name')) for m in skm.get_editor_property('materials')]}, bounds {skm.get_bounds().box_extent}")


M = materials()
if not os.environ.get("UNIFORM_MATERIALS_ONLY"):
    mesh(M)
# The officer's own forearms, shins and feet are cut away under it (M_UniformGloved, create_glove_material.py).
under = EAL.load_asset("/Game/LiveFeed/Bodycam/MI_UniformGloved_MH")
if EAL.does_asset_exist(f"{DIR}/SKM_DutyUniform"):
    MEL.set_material_instance_scalar_parameter_value(under, "UniformOn", 1.0)
    EAL.save_loaded_asset(under)
log("done")
