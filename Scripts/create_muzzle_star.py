# LIVE FEED - M_MuzzleStar: the jagged muzzle flash (2026-12-09, Jack's list 2: "jagged 2-frame flash, random roll,
# ~4000 K core, replacing any soft orb"). Unlit, additive, two-sided; drawn on two planes by ULFMuzzleFlashComponent
# (one facing along the bore, one lying along it). The shape is procedural: a hot core and 5-9 uneven spikes whose
# lengths come from the per-shot Seed, so no two shots look alike.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/create_muzzle_star.py
import unreal

DIR = "/Game/LiveFeed/Weapon"
NAME = "M_MuzzleStar"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

STAR = r"""
// UV: the plane's 0-1 square. Along: 1 = the plane lying along the bore (spikes stretched forward), 0 = face-on.
float2 p = UV * 2.0 - 1.0;
float r = length(p);
float a = atan2(p.y, p.x);
// Uneven spikes: a few sharp lobes with seeded lengths, plus fine jitter so the edge is ragged, not a smooth flower.
float n = 6.0 + floor(frac(Seed * 0.731) * 4.0);
float lobe = pow(abs(cos(a * n * 0.5 + Seed * 3.1)), 6.0);
float len = 0.25 + 0.6 * lobe * (0.55 + 0.45 * frac(sin(floor((a + 3.1416) / 6.2832 * n) * 12.9898 + Seed * 78.233) * 43758.5453));
float jag = 0.06 * frac(sin(a * 57.0 + Seed * 11.0) * 9341.7);
// Lying along the bore: stretch forward (+x), pinch behind.
len *= lerp(1.0, (p.x > 0.0 ? 1.6 : 0.35), Along);
float edge = saturate((len + jag - r) * 9.0);
float core = saturate(1.0 - r / 0.22);
return float2(edge, core);
"""


def scalar(mat, name, default, x, y):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    return p


path = f"{DIR}/{NAME}"
if EAL.does_asset_exist(path):
    mat = EAL.load_asset(path)
    MEL.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset(NAME, DIR, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("used_with_static_lighting", False)

c = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -500, 0)
c.set_editor_property("code", STAR)
c.set_editor_property("description", "Star")
c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
ins = []
for n in ("UV", "Seed", "Along"):
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", n)
    ins.append(ci)
c.set_editor_property("inputs", ins)
MEL.connect_material_expressions(MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -800, -100), "", c, "UV")
MEL.connect_material_expressions(scalar(mat, "Seed", 0.0, -800, 0), "", c, "Seed")
MEL.connect_material_expressions(scalar(mat, "Along", 0.0, -800, 100), "", c, "Along")

edge = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, -50)
edge.set_editor_property("r", True)
edge.set_editor_property("g", False)
MEL.connect_material_expressions(c, "", edge, "")
core = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 50)
core.set_editor_property("r", False)
core.set_editor_property("g", True)
MEL.connect_material_expressions(c, "", core, "")

# Flame: orange-yellow at the spikes, a ~4000 K near-white core.
outer = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -250, -250)
outer.set_editor_property("parameter_name", "SpikeColor")
outer.set_editor_property("default_value", unreal.LinearColor(1.0, 0.55, 0.18, 1.0))
inner = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -250, 200)
inner.set_editor_property("parameter_name", "CoreColor")
inner.set_editor_property("default_value", unreal.LinearColor(1.0, 0.82, 0.62, 1.0))
lerp = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -50, 0)
MEL.connect_material_expressions(outer, "", lerp, "A")
MEL.connect_material_expressions(inner, "", lerp, "B")
MEL.connect_material_expressions(core, "", lerp, "Alpha")
m1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 100, 0)
MEL.connect_material_expressions(lerp, "", m1, "A")
MEL.connect_material_expressions(edge, "", m1, "B")
m2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 250, 0)
MEL.connect_material_expressions(m1, "", m2, "A")
MEL.connect_material_expressions(scalar(mat, "FlashIntensity", 1.0, 100, 150), "", m2, "B")
m3 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 400, 0)
MEL.connect_material_expressions(m2, "", m3, "A")
MEL.connect_material_expressions(scalar(mat, "Brightness", 12.0, 250, 150), "", m3, "B")
MEL.connect_material_property(m3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)
EAL.save_loaded_asset(mat)
unreal.log(f"MUZZLESTAR: saved {path}")
