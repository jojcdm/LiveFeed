"""LiveFeed Round 8. Build only a private exterior parent and update selected existing instances."""
import os, json
from pathlib import Path
import unreal

MOTEL = "/Game/LiveFeed/Motel"
TEX = f"{MOTEL}/Tex"
SCANNED = f"{MOTEL}/Scanned"
MS = "/Game/Fab/Megascans/Surfaces"
ART = os.path.join(unreal.Paths.project_dir(), "ArtRef", "textures_and_ui")

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def folder(p):
    if not EAL.does_directory_exist(p):
        EAL.make_directory(p)


def new_material(path_dir, name):
    folder(path_dir)
    path = f"{path_dir}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path_dir, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def scalar(mat, name, default, x, y, group="Motel"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", default)
    p.set_editor_property("group", group)
    return p


def vector(mat, name, rgba, x, y, group="Motel"):
    p = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", unreal.LinearColor(*rgba))
    p.set_editor_property("group", group)
    return p


def tex_param(mat, name, default, x, y, kind="color"):
    t = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    t.set_editor_property("parameter_name", name)
    t.set_editor_property("group", "Textures")
    t.set_editor_property("texture", EAL.load_asset(default))
    t.set_editor_property("sampler_type", {"color": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                                           "normal": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                                           "masks": unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR}[kind])
    return t


def custom(mat, code, inputs, x, y, desc, out=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out)
    c.set_editor_property("description", desc)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def mask(mat, src, chans, x, y):
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c in chans)
    link(src, "", m, "")
    return m


def finish(mat, path):
    MEL.recompile_material(mat)
    if not EAL.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"MOTEL: built {path}")


# ---------------------------------------------------------------------------------------------------------------
PROJECT = r"""
struct LFMotel
{
    float h2(float2 c) { return frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453); }
    float vn(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + float2(1, 1)), f.x), f.y);
    }
    float fbm(float2 p) { return vn(p) * 0.55 + vn(p * 2.31 + 7.3) * 0.3 + vn(p * 5.17 + 1.9) * 0.15; }
};
LFMotel M;
float3 Nw = normalize(VN);
float3 a = abs(Nw);
float2 uv;
float3 T, B;
if (a.z >= a.x && a.z >= a.y) { uv = WP.xy; T = float3(1, 0, 0); B = float3(0, -1, 0); }
else if (a.x >= a.y)          { uv = float2(WP.y * sign(Nw.x), -WP.z); T = float3(0, sign(Nw.x), 0); B = float3(0, 0, 1); }
else                          { uv = float2(-WP.x * sign(Nw.y), -WP.z); T = float3(-sign(Nw.y), 0, 0); B = float3(0, 0, 1); }
float2 uvA = uv / max(Tile, 1.0);
float2 uvB = float2(uv.x * 0.766 - uv.y * 0.643, uv.x * 0.643 + uv.y * 0.766) / max(Tile2, 1.0) + float2(0.37, 0.71);
// Work in the same plane as the two scans. The old 0.13/cm Z term
// compressed a whole blend cell into 7.7 cm on vertical faces.
// Preserve the existing pattern phase on floors and puddles.
float2 patchUV = a.z >= max(a.x, a.y) ? WP.xy * 0.4 / max(Tile, 1.0) + WP.z * 0.13
                                      : uvA * 1.65;
float nz = M.fbm(patchUV);
float mixB = smoothstep(0.35, 0.65, nz) * Mix;
float up = step(0.7, Nw.z);
float side = 1.0 - step(0.7, a.z);
// Height above the floor level below (floors every FloorEvery cm from FloorZ0): grime and splash-back at the foot of
// every wall, fading over ~30 cm, with a faint wider band.
float zr = fmod(WP.z - FloorZ0 + 100.0 * FloorEvery, FloorEvery);
float grimeN = M.fbm(float2(WP.x + WP.y, WP.z) * 0.02);
float grime = Grime * side * saturate((exp(-zr / 28.0) * 0.85 + exp(-zr / 110.0) * 0.25) * (0.6 + 0.8 * grimeN));
// Water streaks running down from the top of each storey (vertical noise, stretched 25x).
float hcoord = a.x >= a.y ? WP.y : WP.x;
float sN = M.fbm(float2(hcoord * 0.045, WP.z * 0.0018 + hcoord * 0.0007));
float streak = Streaks * side * smoothstep(0.52, 0.8, sN) * saturate(0.35 + zr / FloorEvery);
// World-space surface response. Use one drainage field across asphalt and stripe paint.
float pn = M.fbm(WP.xy / max(PuddleScale, 1.0));
float pth = 1.0 - Puddle;
float puddle = Puddle > 0.0 ? up * smoothstep(pth, pth + 0.05, pn) : 0.0;
float damp = Puddle > 0.0 ? up * smoothstep(pth - 0.12, pth, pn) : 0.0;
float wet = saturate(Wet * lerp(0.6, 1.0, up) + streak * 0.6 + damp * 0.5);
float r8Ground = 0.0;
float r8Shade = 0.0;
float r8Rain = 1.0;
float r8Grit = 0.5;
float r8Pixel = max(length(ddx(WP.xy)),length(ddy(WP.xy)));
// R8.1: lot and painted stripes are at 0 and 0.4 cm. The two decks are at 15 and 301.5 cm.
if (up > 0.5)
{
    float2 worldXY = WP.xy;
    float detail = 1.0 - smoothstep(1.2, 6.0, r8Pixel);
    r8Grit = lerp(0.5, M.vn(worldXY / 9.0 + 4.91), detail);
    if (abs(WP.z) < 2.0 && abs(PuddleScale-420.0)<1.0)
    {
        r8Ground = 1.0;
        // Soft shelter masks for the fixed stalls in create_motel_map. Absent paint assets omit the mask.
        float2 dcar = worldXY - float2(0.0,-700.0);
        // CAR_MASKS
        float wash = M.vn(float2(worldXY.x / 172.0, worldXY.y / 44.0) + 5.8);
        float apron = 1.0 - smoothstep(0.0, 92.0, abs(worldXY.y + 1040.0 + (wash-0.5)*65.0));
        float gutter = 1.0 - smoothstep(0.0, 44.0, abs(worldXY.y + 227.0 + (wash-0.5)*24.0));
        float heightMask = 0.70 * pn + 0.19 * wash + 0.11 * r8Grit + 0.095 * apron + 0.11 * gutter;
        float low = heightMask - 0.36*r8Shade;
        puddle = smoothstep(0.591,0.655,low) * (1.0-r8Shade);
        damp = smoothstep(0.465,0.605,low);
        wet = saturate(0.52 + 0.43*damp + 0.10*(wash-0.5) - 0.39*r8Shade);
        r8Rain = 1.0-r8Shade;
    }
    else if (WP.x >= -420.0 && WP.x <= 1600.0 && WP.y >= -820.0 && WP.y <= 0.0 &&
             (abs(WP.z-15.0)<2.0 || abs(WP.z-301.5)<2.0))
    {
        // The outward edges of the connected decks form an L. Avoid a wet seam at the elbow.
        float2 corner = float2(1420.0-worldXY.x, worldXY.y+(WP.z<100.0?200.0:180.0));
        float edgeDist = length(max(float2(-corner.x,corner.y),0.0));
        edgeDist = min(edgeDist, worldXY.y+(WP.z<100.0?820.0:800.0));
        float border = 1.0-smoothstep(8.0,95.0,edgeDist+24.0*(nz-0.5));
        float splash = smoothstep(0.44,0.70,pn+0.12*(r8Grit-0.5));
        wet = saturate(0.19+0.54*border+0.24*splash);
        puddle = border*smoothstep(0.66,0.79,pn+0.06*(r8Grit-0.5));
        r8Rain = border;
        r8Ground = 1.0;
    }
}
"""

COLOR = PROJECT + r"""
float3 cA = Texture2DSample(BCA, BCASampler, uvA).rgb;
float3 cB = Texture2DSample(BCB, BCBSampler, uvB).rgb;
float3 c = lerp(cA, cB, mixB) * Tint.rgb;
c *= 1.0 + Variation * (nz - 0.5) * 2.0;
c = lerp(dot(c, float3(0.3, 0.59, 0.11)).xxx, c, Saturation);
c *= 1.0 - 0.55 * grime;
c *= lerp(float3(1, 1, 1), float3(0.78, 0.74, 0.66), saturate(streak));   // rust / dirt in the runs
c *= lerp(1.0, 0.6, wet);     // wet porous surfaces darken
c *= lerp(1.0, 0.8, puddle);
c *= 1.0 - 0.12*r8Shade;  // standing water over them
return max(c, 0.0);
"""

RMA = PROJECT + r"""
float3 mA = Texture2DSample(ORMA, ORMASampler, uvA).rgb;
float3 mB = Texture2DSample(ORMB, ORMBSampler, uvB).rgb;
float3 m = lerp(mA, mB, mixB);   // R occlusion, G roughness, B metallic
float rough = saturate(m.g * RoughMul);
rough = saturate(rough + 0.12 * grime);
rough = lerp(rough, rough * 0.35 + 0.06, wet);
rough = saturate(rough + r8Ground * ((r8Grit-0.5)*0.12 + 0.045*r8Shade));
float poolGloss = lerp(0.03,0.045 + 0.046*(1.0-damp) + 0.014*r8Grit,r8Ground);
rough = lerp(rough, poolGloss, puddle);
return float3(rough, m.b * MetalMul, lerp(1.0, m.r, AOAmount));
"""

NORMAL = PROJECT + r"""
float2 nA = Texture2DSample(NA, NASampler, uvA).xy * 2.0 - 1.0;
float2 nB = Texture2DSample(NB, NBSampler, uvB).xy * 2.0 - 1.0;
float3 n = float3(lerp(nA, nB, mixB) * NormalStrength * (1.0 - puddle), 0.0);
// Rain on the puddles: three layers of cells of different size and turn. Every drop lands at a new spot with its own
// size and clock; two rings run out from it and die, so they overlap and never line up.
float r8Resolve = 1.0-r8Ground*smoothstep(0.7,3.6,r8Pixel);
if (puddle > 0.0 && Rain > 0.0 && r8Resolve > 0.0)
{
    float2 add = 0.0;
    for (int L = 0; L < 3; L++)
    {
        float cell = L == 0 ? 15.0 : (L == 1 ? 23.0 : 37.0);
        float an = 0.6 + L * 1.1;
        float2x2 rot = float2x2(cos(an), -sin(an), sin(an), cos(an));
        float2 g = mul(rot, WP.xy) / cell + L * 11.3;
        float2 id = floor(g);
        float tt = Time * lerp(0.7, 1.5, M.h2(id + 5.2)) + M.h2(id) * 17.0;
        float k = floor(tt), ph = tt - k;
        float2 o = float2(M.h2(id + k * 1.37 + 3.1), M.h2(id + k * 2.11 + 7.7)) * 0.5 - 0.25;
        float sz = lerp(0.2, 0.75, M.h2(id + k * 0.71 + 9.4));
        float2 f = frac(g) - 0.5 - o;
        float d = length(f) * cell;
        float r = ph * cell * 0.5 * sz + 0.3;
        float w = lerp(0.35, 0.9, ph);
        float ring = (exp(-pow((d - r) / w, 2.0)) - 0.6 * exp(-pow((d - r * 0.62) / w, 2.0))) * pow(1.0 - ph, 1.6);
        ring *= smoothstep(0.5, 0.36, max(abs(frac(g).x - 0.5), abs(frac(g).y - 0.5))) * step(0.3, M.h2(id + k * 3.3));
        add += mul(f / max(length(f), 1e-3), rot) * ring;
    }
    n.xy += float2(add.x, -add.y) * puddle * Rain * 0.55 * r8Rain * r8Resolve;   // world XY -> this projection's T (x) and B (-y)
}
n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
return normalize(T * n.x + B * n.y + Nw * max(n.z, 0.05));
"""

WHITE = "/Engine/EngineResources/WhiteSquareTexture"
ORM_DEFAULT = f"{TEX}/T_Motel_ORMDefault"
FLAT_NORMAL = "/Engine/EngineMaterials/T_Default_Material_Grid_N"   # a placeholder: unscanned instances use NormalStrength 0


def link(*args):
    if not MEL.connect_material_expressions(*args):
        raise RuntimeError("Material link failed "+str(args[-1]))

def output(*args):
    if not MEL.connect_material_property(*args):
        raise RuntimeError("Material output failed "+str(args[-1]))

def build_surface():
    path = f"{MOTEL}/M_LFExterior_R8"
    mat = new_material(MOTEL, "M_LFExterior_R8")
    mat.set_editor_property("tangent_space_normal", False)
    texs = {
        "BCA": tex_param(mat, "BaseColorA", WHITE, -1500, -600), "BCB": tex_param(mat, "BaseColorB", WHITE, -1500, -450),
        "ORMA": tex_param(mat, "ORMA", ORM_DEFAULT, -1500, -300, "masks"), "ORMB": tex_param(mat, "ORMB", ORM_DEFAULT, -1500, -150, "masks"),
        "NA": tex_param(mat, "NormalA", FLAT_NORMAL, -1500, 0, "normal"), "NB": tex_param(mat, "NormalB", FLAT_NORMAL, -1500, 150, "normal"),
    }
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1500, 300)
    vn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1500, 380)
    tm = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -1500, 460)
    defaults = [("Tile", "TileCm", 200.0), ("Tile2", "Tile2Cm", 260.0), ("Mix", "Mix", 1.0), ("Variation", "Variation", 0.08),
                ("RoughMul", "RoughnessMul", 1.0), ("MetalMul", "MetallicMul", 1.0), ("AOAmount", "AOAmount", 1.0),
                ("NormalStrength", "NormalStrength", 1.0), ("Saturation", "Saturation", 1.0), ("Grime", "Grime", 0.0),
                ("Streaks", "Streaks", 0.0), ("Wet", "Wet", 0.0), ("Puddle", "Puddle", 0.0), ("PuddleScale", "PuddleScaleCm", 250.0),
                ("FloorEvery", "FloorEveryCm", 300.0), ("FloorZ0", "FloorZ0", 0.0), ("Rain", "Rain", 1.0)]
    sc = {}
    for i, (k, n, v) in enumerate(defaults):
        sc[k] = scalar(mat, n, v, -1200, 300 + 70 * i)
    tint = vector(mat, "Tint", (1, 1, 1, 1), -1200, 220)
    common = ["WP", "VN", "Tile", "Tile2", "Mix", "Variation", "Tint", "Grime", "Streaks", "Wet", "Puddle", "PuddleScale",
              "FloorEvery", "FloorZ0"]
    outs = [
        (COLOR, ["BCA", "BCB", "Saturation"], "MotelColor", -500),
        (RMA, ["ORMA", "ORMB", "RoughMul", "MetalMul", "AOAmount"], "MotelRMA", 0),
        (NORMAL, ["NA", "NB", "NormalStrength", "Time", "Rain"], "MotelNormal", 500),
    ]
    nodes = []
    for code, extra, desc, y in outs:
        names = common + extra
        c = custom(mat, code, names, -600, y, desc)
        for n in names:
            src = {"WP": wp, "VN": vn, "Tint": tint, "Time": tm}.get(n) or texs.get(n) or sc.get(n)
            link(src, "", c, n)
        nodes.append(c)
    output(nodes[0], "", unreal.MaterialProperty.MP_BASE_COLOR)
    output(mask(mat, nodes[1], "r", -250, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    output(mask(mat, nodes[1], "g", -250, 80), "", unreal.MaterialProperty.MP_METALLIC)
    output(mask(mat, nodes[1], "b", -250, 160), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    output(nodes[2], "", unreal.MaterialProperty.MP_NORMAL)
    finish(mat, path)
    return mat


# ---------------------------------------------------------------------------------------------------------------
def require(ok,why):
    if not ok: raise RuntimeError(why)

def loaded(key):
    obj=EAL.load_asset('/Game/'+key)
    require(obj,'Missing '+key)
    return obj

def value(obj,key):
    return MEL.get_material_instance_scalar_parameter_value(obj,key)

def paint_values(obj,values):
    # Read back actual overrides. Some engine builds report a false setter result.
    for k,v in values.items():
        MEL.set_material_instance_scalar_parameter_value(obj,k,float(v))
    MEL.update_material_instance(obj)
    return all(abs(value(obj,k)-v)<.001 for k,v in values.items())

def textures(obj):
    snap={}
    for k in ('BaseColorA','BaseColorB','NormalA','NormalB','ORMA','ORMB'):
        t=MEL.get_material_instance_texture_parameter_value(obj,k)
        snap[k]=t.get_path_name() if t else None
    return snap

def shelters(cars):
    pieces=[]
    for i,(cx,angle,hw,hl) in enumerate(((250,3,85,201),(850,-2,91,234),(1150,4,83,193),(1750,-5,94,223))):
        if str(i) not in cars: continue
        import math
        c=math.cos(math.radians(angle))
        s=math.sin(math.radians(angle))
        pieces.append(f"""
        float2 delta{i} = dcar - float2({cx}.0,0.0);
        float2 local{i} = mul(float2x2({c:.7f},{s:.7f},{-s:.7f},{c:.7f}), delta{i});
        float2 sd{i} = abs(local{i})-float2({hw-22}.0,{hl-22}.0);
        float dist{i} = length(max(sd{i},0.0))+min(max(sd{i}.x,sd{i}.y),0.0)-22.0;
        r8Shade = max(r8Shade,1.0-smoothstep(-26.0,24.0,dist{i}+12.0*(r8Grit-0.5)));
        """)
    return ''.join(pieces)

def install(plan,root):
    global COLOR,RMA,NORMAL
    require(not EAL.does_asset_exist('/Game/'+plan['new']),'R8 material already exists')
    for path in (WHITE,ORM_DEFAULT,FLAT_NORMAL):
        require(EAL.load_asset(path),'Missing material input '+path)
    src=loaded('LiveFeed/Motel/M_MotelSurface')
    snapshot={}
    original_values={}
    for key in plan['ground']:
        obj=loaded(key)
        require(obj.get_editor_property('parent')==src,'Unexpected parent '+key)
        snapshot[key]=textures(obj)
        original_values[key]={k:value(obj,k) for k in ('PuddleScaleCm','Wet','TileCm')}
        if plan['ground'][key]==1:
            require(abs(original_values[key]['PuddleScaleCm']-420)<1,'Unexpected lot scale '+key+' '+str(original_values[key]))
    masks=shelters(plan['cars'])
    COLOR,RMA,NORMAL=[s.replace('// CAR_MASKS',masks) for s in (COLOR,RMA,NORMAL)]
    parent=build_surface()
    expected={}
    for key in plan['ground']:
        obj=loaded(key)
        obj.set_editor_property('parent',parent)
        MEL.update_material_instance(obj)
        params=original_values[key]
        unreal.log('LIVE FEED: R8.1 ground '+key+' '+str(params))
        require(EAL.save_loaded_asset(obj,only_if_is_dirty=False),'Save failed '+key)
        expected[key]=params
    for idx,key in plan['cars'].items():
        obj=loaded(key)
        names={str(k).lower() for k in MEL.get_scalar_parameter_names(obj.get_editor_property('parent'))}
        lo,hi,grain=[(.065,.212,.73),(.078,.247,.81),(.099,.285,.66),(.085,.251,.78)][int(idx)]
        proposed={'Min Roughness':lo,'Max Roughness':hi,'Orange Peel Strength':grain,'Dirt Roughness PI':.49,'Dust Roughness PI':.58}
        params={k:v for k,v in proposed.items() if k.lower() in names}
        if 'Min Roughness' not in params or 'Max Roughness' not in params:
            unreal.log_warning('LIVE FEED: R8 skipped unrecognized paint '+key)
            continue
        try:
            changed=paint_values(obj,params)
        except (KeyError, TypeError, ValueError, RuntimeError) as exc:
            unreal.log_warning('LIVE FEED: R8.1 paint parameter readback failed '+key+' '+str(exc))
            changed=False
        if not changed:
            unreal.log_warning('LIVE FEED: R8.1 skipped paint with unavailable overrides '+key)
            continue
        require(EAL.save_loaded_asset(obj,only_if_is_dirty=False),'Paint save failed '+key)
        expected[key]=params
    (root/'expected.json').write_text(json.dumps(dict(values=expected,textures=snapshot),indent=2))

def verify(plan,root):
    exp=json.loads((root/'expected.json').read_text())
    parent=loaded(plan['new'])
    for key,params in exp['values'].items():
        obj=loaded(key)
        if key in plan['ground']:
            require(obj.get_editor_property('parent')==parent and textures(obj)==exp['textures'][key],'Reload mismatch '+key)
        for k,v in params.items():
            require(abs(value(obj,k)-v)<.001,'Reload mismatch '+key+' '+k)
        unreal.log('LIVE FEED: verified '+key)
    require(set(plan['ground'])<=set(exp['values']),'Incomplete ground pass')

if 'LF_R8_RUN' in os.environ:
    run=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'R8Reviews'/os.environ['LF_R8_RUN']
    mode=os.environ['LF_MODE']
    {'install':install,'verify':verify}[mode](json.loads((run/'plan.json').read_text()),run)
    unreal.log('LIVE FEED: R8 OK '+mode+' '+run.name)
