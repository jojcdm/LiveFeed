# LIVE FEED - the blood materials in /Game/LiveFeed/Blood, used by Source/LiveFeed/Suspect/LFBlood.cpp:
#   M_Blood       threads and drops in the air (instanced meshes, opaque, wet)
#   M_BloodSpot   landed spots (flat instanced discs)
#   M_BloodMist   the short fine mist of a hit (instanced planes; custom data 0 = density, 1 = turn)
#   M_BloodPool   decal: Grow = radius in cm, Box = half size of the decal in cm, Dry 0..1
#   M_BloodSplash decal on a wall behind a hit: Grow 0..1 = how far the runs have come down, Thin 0..1 = thrown from far
#   M_BloodSmear  decal: dragged blood, the long way is the picture's height
#   M_BloodSkin   decal on bare skin: a small hole and runs from it (Grow 0..1)
# Everything is procedural. Run: Scripts/lf_tool.sh py Scripts/create_blood_assets.py
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/LiveFeed/Blood"
MP = unreal.MaterialProperty
F = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3, 4: unreal.CustomMaterialOutputType.CMOT_FLOAT4}

HASH = "#define H(c) frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453)\n"


def make(name):
    path = f"{DIR}/{name}"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())


def node(m, cls, x=0, y=0):
    return MEL.create_material_expression(m, cls, x, y)


def scalar(m, name, value, y):
    p = node(m, unreal.MaterialExpressionScalarParameter, -900, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", value)
    return p


def const(m, v, y):
    if isinstance(v, tuple):
        c = node(m, unreal.MaterialExpressionConstant3Vector, -300, y)
        c.set_editor_property("constant", unreal.LinearColor(v[0], v[1], v[2], 1))
    else:
        c = node(m, unreal.MaterialExpressionConstant, -300, y)
        c.set_editor_property("r", v)
    return c


def custom(m, code, inputs, size, x, y, name):
    c = node(m, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", F[size])
    c.set_editor_property("description", name)
    ins = []
    for k in inputs:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", k)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    for k, src in inputs.items():
        MEL.connect_material_expressions(src[0], src[1], c, k)
    return c


def done(m):
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


def wet(name, color, rough):
    m = make(name)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    MEL.connect_material_property(const(m, color, 0), "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(const(m, rough, 100), "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(const(m, 0.5, 200), "", MP.MP_SPECULAR)
    done(m)


def mist():
    m = make("M_BloodMist")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1100, 0)
    data = []
    for i in range(2):
        d = node(m, unreal.MaterialExpressionPerInstanceCustomData, -1100, 150 + 120 * i)
        d.set_editor_property("data_index", i)
        data.append(d)
    o = custom(m, HASH + r"""
// Droplets too small to see one by one, drawn out along their way (the picture's x): specks of three sizes in a thin haze.
float2 p = UV * 2 - 1;
float r = length(p);
float n = sin(p.x * 5.3 + T * 3 + sin(p.y * 6.1 + T)) * sin(p.y * 4.7 + T * 5 + sin(p.x * 5.9));
float soft = saturate(1 - r - n * 0.30);
float sum = 0;
float3 scale = float3(9, 17, 29);
for (int i = 0; i < 3; ++i)
{
    float2 q = float2(p.x * 0.45, p.y) * scale[i] + T * (9 + 4 * i);
    float2 c = floor(q);
    float2 f = frac(q) - 0.5 + (float2(H(c), H(c + 7.7)) - 0.5) * 0.62;
    float s = 0.10 + 0.20 * H(c + 1.9);
    sum += smoothstep(s, s * 0.4, length(f)) * step(0.50, H(c + 3.1)) * (0.5 + 0.5 * H(c + 5.3));
}
return saturate(D * (soft * soft * 0.30 + sum * soft * 0.75));
""", {"UV": (uv, ""), "D": (data[0], ""), "T": (data[1], "")}, 1, -600, 0, "Mist")
    MEL.connect_material_property(const(m, (0.085, 0.0042, 0.0032), -200), "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(const(m, 0.6, -100), "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(o, "", MP.MP_OPACITY)
    done(m)


def decal(name, code, params, rough_wet=0.07):
    """code returns float2(cover, thickness 0..1)."""
    m = make(name)
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -900, -200)
    ins = {"UV": (uv, "")}
    for i, (k, v) in enumerate(params.items()):
        ins[k] = (scalar(m, k, v, i * 100), "")
    dry = scalar(m, "Dry", 0.0, 600)
    s = custom(m, HASH + code.replace("RETURN(", "return float4(0, 0, "), ins, 4, -600, 0, name)
    col = custom(m, r"""
float3 c = lerp(float3(0.075, 0.0046, 0.0034), float3(0.017, 0.0010, 0.0008), saturate(S.w));
return lerp(c, float3(0.020, 0.0050, 0.0034), Dry * 0.8);
""", {"S": (s, ""), "Dry": (dry, "")}, 3, -200, -100, "Colour")
    ro = custom(m, f"return lerp(lerp(0.30, {rough_wet}, saturate(S.w * 1.6)), 0.5, Dry * 0.8);", {"S": (s, ""), "Dry": (dry, "")}, 1, -200, 100, "Rough")
    op = custom(m, "return saturate(S.z);", {"S": (s, "")}, 1, -200, 250, "Cover")
    MEL.connect_material_property(col, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(ro, "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(op, "", MP.MP_OPACITY)
    done(m)


POOL = r"""
float2 p = (UV * 2 - 1) * Box;
float r = length(p), a = atan2(p.y, p.x);
float n = sin(p.x * 0.21 + Seed + sin(p.y * 0.17)) * sin(p.y * 0.24 + Seed * 1.7 + sin(p.x * 0.19));
float f = sin(p.x * 0.9 + sin(p.y * 0.7 + Seed)) * sin(p.y * 0.8 + sin(p.x * 0.6));
// Surface tension rounds it: only broad bulges, and one or two tongues where the floor leads it on.
float edge = Grow * (1 + 0.16 * sin(a + Seed * 1.3) + 0.13 * sin(a * 2 + Seed) + 0.06 * sin(a * 3 + Seed * 2.3) + 0.09 * n) + f * min(Grow * 0.012, 0.2);
float d = edge - r;
RETURN(smoothstep(0.0, 0.35, d), pow(saturate(d / (2.5 + Grow * 0.22)), 0.8));
"""

SPLASH = r"""
float2 p = UV * 2 - 1;
float2 c = float2(0, -0.35);
float2 q = p - c;
float r = length(q), best = 0, thick = 0;
float2 scale[4] = { float2(7, 0.36), float2(13, 0.34), float2(25, 0.32), float2(44, 0.30) };
for (int i = 0; i < 4; ++i)
{
    float g = scale[i].x;
    float2 cell = floor(q * g), f = frac(q * g);
    float h0 = H(cell + Seed), h1 = H(cell + Seed + 17.3), h2 = H(cell + Seed + 31.9), h3 = H(cell + Seed + 53.1);
    float2 at = (cell + 0.5) / g;
    float far = length(at);
    float2 u = at / max(far, 0.001);
    float2 d = f - (0.3 + 0.4 * float2(h0, h1));
    float stretch = 1 + 1.3 * far;
    float size = scale[i].y * (0.25 + 0.75 * h2) * saturate(1.15 - far);
    float there = step(h3, (i == 0 ? 0.75 : 0.62) * exp(-far * far * (i < 2 ? 7.0 : 3.6)) * (1 - 0.35 * Thin));
    float s = there * smoothstep(size, size * 0.7, length(float2(dot(d, u) / stretch, dot(d, float2(-u.y, u.x)))));
    best = max(best, s);
    thick = max(thick, s * (i < 2 ? 0.8 : 0.35));
}
// Where most of it hit: ragged blots that run together.
float n = sin(q.x * 23 + Seed + sin(q.y * 19)) * sin(q.y * 21 + Seed * 2 + sin(q.x * 27));
float core = smoothstep(0.17, 0.12, r + n * 0.07 + Thin * 0.09);
best = max(best, core); thick = max(thick, core);
// Runs: each starts at a heavy spot, goes down, slows and keeps a bead at its end.
for (int k = 0; k < 6; ++k)
{
    float a = H(float2(k, Seed)), b = H(float2(k + 9.0, Seed)), e = H(float2(k + 21.0, Seed));
    float x0 = (a - 0.5) * 0.42, y0 = (b - 0.5) * 0.22;
    float len = Grow * (0.18 + 0.85 * e * e) * (1 - Thin * 0.5);
    float x = q.x - x0 - 0.006 * sin(q.y * 31 + k * 2.1);
    float y = q.y - y0;
    float w = lerp(0.011, 0.006, saturate(y / max(len, 0.01)));
    float run = step(0, y) * smoothstep(len, len - 0.02, y) * smoothstep(w, w * 0.6, abs(x));
    run = max(run, smoothstep(0.016, 0.010, length(float2(x, (y - len) * 0.7))) * step(0.05, len));
    best = max(best, run); thick = max(thick, run * 0.75);
}
RETURN(best * smoothstep(1.0, 0.9, max(abs(p.x), abs(p.y))), thick);
"""

SMEAR = r"""
float2 p = UV * 2 - 1;
float x = p.x + 0.10 * sin(p.y * 2.3 + Seed);
float lane = floor((x + 1) * 13);
float s0 = H(float2(lane, Seed)), s1 = H(float2(lane, Seed + 5));
float streak = 0.35 + 0.65 * smoothstep(0.15, 0.6, s0 + 0.25 * sin(p.y * (3 + 5 * s1) + s0 * 9));
float ends = smoothstep(1.0, 0.45 + 0.3 * s1, abs(p.y));
float side = smoothstep(0.95, 0.5, abs(x) + 0.12 * sin(p.y * 7 + Seed));
float c = streak * ends * side;
RETURN(c * 0.85, c * 0.5);
"""

SKIN = r"""
float2 p = UV * 2 - 1;
float2 q = p - float2(0, -0.5);
float a = atan2(q.y, q.x), r = length(q) * (1 + 0.14 * sin(a * 3 + Seed) + 0.08 * sin(a * 7 + Seed));
float hole = smoothstep(0.085, 0.065, r);
float ring = smoothstep(0.17 + 0.12 * Grow, 0.08, r);
float best = max(hole, ring * 0.8), thick = max(hole, ring * 0.4);
for (int k = 0; k < 4; ++k)
{
    float e = H(float2(k, Seed)), b = H(float2(k + 4.0, Seed));
    float len = Grow * (0.45 + 1.0 * e);
    float x = q.x - (b - 0.5) * 0.16 - 0.035 * sin(q.y * (4 + 3 * b) + k) ;
    float w = 0.030 + 0.020 * b;
    float run = step(0, q.y) * smoothstep(len, len - 0.07, q.y) * smoothstep(w, w * 0.5, abs(x));
    best = max(best, run * 0.95); thick = max(thick, run * 0.6);
}
RETURN(best * smoothstep(1.0, 0.92, max(abs(p.x), abs(p.y))), lerp(thick, 1, hole));
"""

if not EAL.does_directory_exist(DIR):
    EAL.make_directory(DIR)
wet("M_Blood", (0.0115, 0.00045, 0.00035), 0.13)   # nearly black but for its highlights: under the weapon light anything lighter reads as red yarn
wet("M_BloodSpot", (0.034, 0.0019, 0.0015), 0.24)
mist()
decal("M_BloodPool", POOL, {"Grow": 10.0, "Box": 40.0, "Seed": 0.0}, 0.13)   # a sharper mirror sparkled like snow where body and light meet (P3-17)
decal("M_BloodSplash", SPLASH, {"Grow": 0.5, "Thin": 0.0, "Seed": 0.0})
decal("M_BloodSmear", SMEAR, {"Seed": 0.0}, 0.15)
decal("M_BloodSkin", SKIN, {"Grow": 0.5, "Seed": 0.0})
unreal.log("LIVE FEED blood materials built")
