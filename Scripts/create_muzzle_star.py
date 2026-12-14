# LIVE FEED - M_MuzzleStar: the burning gas in front of the muzzle. The name is from the first version, a star with sharp
# points; Jack, 2026-12-12: "the gun fire effect is a cartoonish flash". Now a soft, uneven ball of gas with a white core
# and an orange edge, drawn for one frame on a plane that ULFMuzzleFlashComponent turns to the camera. Unlit, additive. The
# shape comes from warped noise and the per-shot Seed, so no two shots look alike; Burn (0-1) is how much gas is burning.
# Run: Scripts/lf_tool.sh py Scripts/create_muzzle_star.py
import unreal

DIR = "/Game/LiveFeed/Weapon"
NAME = "M_MuzzleStar"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

GAS = r"""
struct FGas
{
    float H(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
    float N(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(H(i), H(i + float2(1, 0)), f.x), lerp(H(i + float2(0, 1)), H(i + float2(1, 1)), f.x), f.y);
    }
    float F(float2 p) { return 0.5 * N(p) + 0.27 * N(p * 2.07 + 11.3) + 0.15 * N(p * 4.3 + 27.1) + 0.08 * N(p * 8.9 + 5.7); }
};
FGas g;
// The bore runs along +x, the muzzle is at about x = -0.42. The plane is twice as large as the gas.
// A pistol's flash on a camera's sensor (S3-18) is a burnt-out patch without any drawing inside: lopsided, white to its rim, with a
// soft, thin warm edge that the lens spreads. Nothing in it is sharp; only its outline differs from shot to shot.
float2 p = (UV * 2.0 - 1.0) * 2.0;
float2 s = float2(Seed * 3.71, Seed * 1.93);
float2 m = p - float2(-0.26 + 0.22 * g.H(s), 0.30 * (g.H(s + 3.1) - 0.5));
float a = atan2(m.y, m.x);
float lop = 1.0 + 0.24 * sin(a + 6.28 * g.H(s + 1.7)) + 0.20 * sin(2.0 * a + 6.28 * g.H(s + 5.3)) + 0.12 * sin(3.0 * a + 6.28 * g.H(s + 8.1));
float r = length(m) / (0.62 * lop * lerp(0.75, 1.15, Burn));
r *= lerp(0.8, 1.25, g.F(p * 1.3 + s));
float core = exp(-r * r * 1.7);
float heat = smoothstep(0.18, 0.75, core);
float fade = 1.0 - smoothstep(1.15, 1.9, length(p));
float glow = 0.16 * exp(-r * 1.5);
float3 edge = float3(1.0, 0.42, 0.12), mid = float3(1.0, 0.74, 0.42), hot = float3(1.0, 0.95, 0.86);
float3 col = lerp(lerp(edge, mid, saturate(heat * 2.0)), hot, saturate(heat * 2.0 - 1.0));
return (col * (core * 0.5 + 4.5 * heat * heat) + edge * glow) * fade;
"""


def node(cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, b, pin):
    if not MEL.connect_material_expressions(a, "", b, pin):
        raise RuntimeError(f"MUZZLESTAR: pin {pin} not connected")


def scalar(name, default, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=default)


path = f"{DIR}/{NAME}"
if EAL.does_asset_exist(path):
    mat = EAL.load_asset(path)
    MEL.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset(NAME, DIR, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("enable_responsive_aa", True)   # it exists for one frame: keep TSR from smearing it into the next ones
mat.set_editor_property("used_with_static_lighting", False)

c = node(unreal.MaterialExpressionCustom, -500, 0, code=GAS, description="BurningGas", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
src = {"UV": node(unreal.MaterialExpressionTextureCoordinate, -800, -100), "Seed": scalar("Seed", 0.0, -800, 0), "Burn": scalar("Burn", 0.5, -800, 100)}
ins = []
for n in src:
    i = unreal.CustomInput()
    i.set_editor_property("input_name", n)
    ins.append(i)
c.set_editor_property("inputs", ins)
for n, e in src.items():
    link(e, c, n)
m1 = node(unreal.MaterialExpressionMultiply, -200, 0)
link(c, m1, "A")
link(scalar("FlashIntensity", 1.0, -400, 200), m1, "B")
m2 = node(unreal.MaterialExpressionMultiply, 0, 0)
link(m1, m2, "A")
link(scalar("Brightness", 1.5, -200, 200), m2, "B")
# Relative to the camera's exposure (R0-37: at a fixed luminance it vanished against the lit range).
inv = node(unreal.MaterialExpressionEyeAdaptationInverse, 300, 0)
one = node(unreal.MaterialExpressionConstant, 100, 150, r=1.0)
pins = [str(n) for n in MEL.get_material_expression_input_names(inv)]
link(m2, inv, pins[0])
link(one, inv, pins[1])
MEL.connect_material_property(inv, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)
EAL.save_loaded_asset(mat)
unreal.log(f"LIVE FEED: saved {path}")
