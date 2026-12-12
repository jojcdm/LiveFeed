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
// Second pass (2026-12-09): hard-edged petals instead of a lobed glow. 5-9 thin diamond petals at uneven angles, each
// with its own seeded length and width and a ragged (notched) edge, round a small hot core. Edges are cut at one pixel
// (fwidth), and the brightness stays low enough that the petals don't all clip and bloom into one soft orb.
// UV: the plane's 0-1 square. Along: 1 = the plane lying along the bore (petals stretched forward), 0 = face-on.
float2 p = UV * 2.0 - 1.0;
float r = length(p);
float a = atan2(p.y, p.x);
float n = 5.0 + floor(frac(Seed * 0.731) * 5.0);
float m = 0.0;
for (int i = 0; i < 9; i++)
{
    if (i < n)
    {
        float fi = i + 1.0;
        float h1 = frac(sin(fi * 12.9898 + Seed * 78.233) * 43758.5453);
        float h2 = frac(sin(fi * 39.346 + Seed * 11.135) * 24634.6345);
        float h3 = frac(sin(fi * 73.156 + Seed * 5.37) * 15731.743);
        float ang = (i + 0.8 * (h1 - 0.5)) * 6.2832 / n;
        float2 dir = float2(cos(ang), sin(ang));
        float al = dot(p, dir);
        float perp = abs(p.x * dir.y - p.y * dir.x);
        float len = (0.4 + 0.55 * h2) * lerp(1.0, (dir.x > 0.0 ? 1.5 : 0.3), Along);
        float t = saturate(al / len);
        // Diamond petal: widest a quarter of the way out, a sharp point at the tip.
        float w = (0.035 + 0.045 * h3) * (t < 0.25 ? 0.5 + 2.0 * t : (1.0 - t) / 0.75);
        // Ragged edge: the width steps in and out along the petal.
        w *= 0.7 + 0.3 * frac(sin(floor(al * 16.0 + h1 * 7.0) * 91.7 + Seed) * 4375.85);
        float d = w - perp;
        float s = (al > 0.0 && al < len) ? saturate(d / max(fwidth(d), 1e-4)) : 0.0;
        m = max(m, s * (1.0 - 0.55 * t));   // hotter at the root, dimmer towards the tip
    }
}
float cd = 0.12 + 0.025 * sin(a * 7.0 + Seed) - r;
float core = saturate(cd / max(fwidth(cd), 1e-4));
m = max(m, core);
return float2(m, core);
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
# A flash that exists for one or two frames: keep TSR from smearing it into the frames around it.
try:
    mat.set_editor_property("enable_responsive_aa", True)
except Exception as e:
    unreal.log_warning(f"MUZZLESTAR: no responsive AA flag ({e})")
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
MEL.connect_material_expressions(scalar(mat, "Brightness", 5.0, 250, 150), "", m3, "B")
# Relative to the camera's exposure, so the flame is as hot in the bright range as in a dark room (R0-37: at a fixed
# luminance it vanished against the lit range). x3 clips the core and the petals' roots, not their tips.
inv = MEL.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptationInverse, 700, 0)
gain = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 550, 0)
gain.set_editor_property("const_b", 3.0)
MEL.connect_material_expressions(m3, "", gain, "A")
one = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, 550, 150)
one.set_editor_property("r", 1.0)
pins = [str(n) for n in MEL.get_material_expression_input_names(inv)]
unreal.log(f"LIVE FEED: eye adaptation inverse pins {pins}")
if not (MEL.connect_material_expressions(gain, "", inv, pins[0]) and MEL.connect_material_expressions(one, "", inv, pins[1])):
    raise RuntimeError("MUZZLESTAR: exposure node not connected")
MEL.connect_material_property(inv, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)
EAL.save_loaded_asset(mat)
unreal.log(f"MUZZLESTAR: saved {path}")
