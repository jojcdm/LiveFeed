# LIVE FEED - creates the bodycam lens material, the footage-look material and the DA_Bodycam tuning asset. Safe to re-run.
import unreal

FOLDER = "/Game/LiveFeed/Bodycam"
MAT_NAME = "M_BodycamLens"
DA_NAME = "DA_Bodycam"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

LENS_HLSL = r"""
// Resampling (2026-12-08, player feedback "the smoke looks pixelated and not fluid"): the barrel distortion keeps the
// corners in frame by magnifying the centre ~1.33x (fc ~1.32 at K1 0.25, K2 0.06). That fetch used to be a point
// sample, so every third row and column in the middle of the picture was doubled: thin smoke strands came out
// stair-stepped and shimmered as they moved. Now a Catmull-Rom bicubic built from 5 bilinear taps (sharp, no blocks).
struct FLFLensSample
{
    float3 S(float2 uv) { return SceneTextureLookup(ViewportUVToBufferUV(uv), 14, true).rgb; }
    float3 Bicubic(float2 uv, float2 size, float2 inv)
    {
        float2 sp = uv * size;
        float2 tc = floor(sp - 0.5) + 0.5;
        float2 f = sp - tc;
        float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
        float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
        float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
        float2 w3 = f * f * (-0.5 + 0.5 * f);
        float2 w12 = w1 + w2;
        float2 t0 = (tc - 1.0) * inv;
        float2 t3 = (tc + 2.0) * inv;
        float2 t12 = (tc + w2 / w12) * inv;
        float a = w12.x * w0.y, b = w0.x * w12.y, m = w12.x * w12.y, e = w3.x * w12.y, g = w12.x * w3.y;
        float3 r = S(float2(t12.x, t0.y)) * a + S(float2(t0.x, t12.y)) * b + S(t12) * m + S(float2(t3.x, t12.y)) * e
                 + S(float2(t12.x, t3.y)) * g;
        return max(r / (a + b + m + e + g), 0.0);
    }
};
FLFLensSample ls;
float2 inv = View.ViewSizeAndInvSize.zw;
float2 vsz = View.ViewSizeAndInvSize.xy;
float aspect = View.ViewSizeAndInvSize.x * inv.y;
float2 c = UV - 0.5;
float2 p = float2(c.x * aspect, c.y);
float r2 = dot(p, p);
float rc2 = 0.25 * aspect * aspect + 0.25;
float f  = 1.0 + K1 * r2  + K2 * r2  * r2;
float fc = 1.0 + K1 * rc2 + K2 * rc2 * rc2;
float2 d = c * (f / fc);
float rn = saturate(r2 / rc2);
// Lateral colour: none in the middle, growing through the outer part of the frame (Chroma ~ px at 1280 wide).
float caW = smoothstep(0.3, 1.0, rn);
float ca = Chroma * 0.0008 * caW * caW / max(length(d), 0.05);
float2 uvR = d * (1.0 + ca) + 0.5;
float2 uvG = d + 0.5;
float2 uvB = d * (1.0 - ca) + 0.5;
float3 col;
col.r = ls.Bicubic(uvR, vsz, inv).r;
col.g = ls.Bicubic(uvG, vsz, inv).g;
col.b = ls.Bicubic(uvB, vsz, inv).b;
// Fixed-focus lens: the near field (hands, gun, flashlight at 30-40 cm) is a little soft. Thin-lens blur circle
// ~ (FocusCm / depth - 1), NearBlurPx across (at 1280 wide) at NearAtCm, at most twice that; 12-tap disc gather that
// ignores taps much further away, so the sharp background is not smeared into the near edge. Done here, after
// tonemapping, so it cannot change what the auto exposure meters.
float dep = SceneTextureLookup(ViewportUVToBufferUV(uvG), 1, false).r;
float rad = 0.5 * NearBlurPx * View.ViewSizeAndInvSize.x / 1280.0
    * min(max(FocusCm / max(dep, 1.0) - 1.0, 0.0) / max(FocusCm / NearAtCm - 1.0, 0.01), 2.0);
if (rad > 0.35)
{
    float3 acc = col;
    float wsum = 1.0;
    for (int i = 0; i < 12; i++)
    {
        float a = i * 2.39996;
        float2 uv2 = uvG + float2(cos(a), sin(a)) * rad * sqrt((i + 0.5) / 12.0) * inv;
        float dd = SceneTextureLookup(ViewportUVToBufferUV(uv2), 1, false).r;
        float w = dd < dep * 1.5 + 5.0 ? 1.0 : 0.0;
        acc += ls.S(uv2) * w;
        wsum += w;
    }
    col = acc / wsum;
}
float2 px = inv * (1.0 + EdgeSoft * 3.0 * rn);
// The sharpen's neighbours are at the same magnified spot, so they are filtered too (a point sample here put the
// doubled-pixel steps straight back through the sharpen).
float3 n0 = ls.S(uvG + float2(px.x, 0));
float3 n1 = ls.S(uvG - float2(px.x, 0));
float3 n2 = ls.S(uvG + float2(0, px.y));
float3 n3 = ls.S(uvG - float2(0, px.y));
float3 blur = (n0 + n1 + n2 + n3) * 0.25;
float sharpAmt = (Sharpen * (1.0 - rn) - EdgeSoft * rn * 1.5) * saturate(1.0 - rad);
col = max(col + (col - blur) * sharpAmt, 0.0);
float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
float knee = 1.0 - HighlightClip * 0.35;
col = lerp(col, float3(1,1,1), saturate((luma - knee) / max(1.0 - knee, 0.01)) * HighlightClip);
float2 blockUV = (floor(UV * View.ViewSizeAndInvSize.xy / 8.0) * 8.0 + 4.0) * inv;
float2 bd = (blockUV - 0.5) * (f / fc) + 0.5;
float3 blockCol = SceneTextureLookup(ViewportUVToBufferUV(bd), 14, false).rgb;
float flat = saturate(1.0 - length(col - blur) * 12.0);
float darkness = saturate(1.0 - luma * 3.0);
col = lerp(col, lerp(col, blockCol, 0.5), Compression * flat * darkness);
float2 pix = floor(UV * View.ViewSizeAndInvSize.xy);
float t = frac(FrameTime * 0.37) * 1000.0;
float nL = frac(sin(dot(pix + t, float2(12.9898, 78.233))) * 43758.5453) - 0.5;
float nC = frac(sin(dot(pix + t * 1.7, float2(39.3468, 11.135))) * 24634.6345) - 0.5;
float noiseAmt = Noise * 0.09 * lerp(1.0, 0.35, saturate(luma * 1.5));
col += nL * noiseAmt + float3(nC, -nC * 0.5, nC * 0.3) * noiseAmt * 0.4;
col *= 1.0 - Vignette * pow(rn, 1.6) * 0.85;
// Lens housing: a soft extra darkening of the extreme corners only (not a hard round mask).
float cm = smoothstep(0.55, 1.05, rn);
col *= 1.0 - CornerMask * cm * cm;
// Muzzle flash caught by the rolling shutter: only rows exposing during the ~2 ms flash saw it.
// The flash light is lit for the whole rendered frame, so rows outside the band are pulled back down.
float edge = 0.025;
float band = smoothstep(FlashTop - edge, FlashTop + edge, UV.y) * (1.0 - smoothstep(FlashBottom - edge, FlashBottom + edge, UV.y));
float fb = saturate(FlashBand);
// Only brighten the band (pulling the other rows down read as a split screen, 2026-12-09).
col *= 1.0 + 0.35 * fb * band;
col += float3(0.10, 0.06, 0.02) * fb * band * (1.0 - saturate(luma));
return saturate(col);
"""

PARAMS = {
    "K1": 0.25, "K2": 0.06, "Chroma": 0.5, "Vignette": 0.4, "CornerMask": 0.5, "EdgeSoft": 0.12,
    "Noise": 0.3, "Sharpen": 0.3, "Compression": 0.08, "HighlightClip": 0.6,
    "FlashBand": 0.0, "FlashTop": 0.0, "FlashBottom": 1.0,
    "NearBlurPx": 2.5, "NearAtCm": 35.0, "FocusCm": 300.0,
}

FOOTAGE_NAME = "M_FootageLook"

# Real bodycam footage is a cheap sensor recorded at a low H.264 bitrate (720p at ~2.8 Mb/s). Measured on real Axon
# clips: little static grain; shadow noise that crawls frame to frame; fine detail smeared to mush in dark, flat areas
# and in fast motion, with mild 8x8 blocking; colour at half resolution; lifted blacks; muted colour.
# Runs after tonemapping, after the lens pass, so the values are display code values (x255).
FOOTAGE_HLSL = r"""
// Integer hash and smooth value noise (2026-12-11: the old sin() hash drew a woven pattern on flat dark areas).
struct FLFNoise
{
    float3 H(uint3 v)
    {
        v = v * 1664525u + 1013904223u;
        v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
        v ^= v >> 16u;
        v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
        return float3(v) * (2.0 / 4294967295.0) - 1.0;
    }
    float3 Smooth(float2 p, uint s)
    {
        float2 i = floor(p), f = p - i;
        f = f * f * (3.0 - 2.0 * f);
        uint2 u = uint2(i);
        return lerp(lerp(H(uint3(u, s)), H(uint3(u + uint2(1, 0), s)), f.x),
                    lerp(H(uint3(u + uint2(0, 1), s)), H(uint3(u + uint2(1, 1), s)), f.x), f.y);
    }
    // The encoder refreshes flat dark areas only every few frames, so the blotches crawl instead of boiling.
    float3 Blotch(float2 p, float key, uint seed)
    {
        float k = floor(key);
        return lerp(Smooth(p, seed + uint(k)), Smooth(p, seed + uint(k) + 1u), key - k);
    }
};
FLFNoise ns;
float2 vs = View.ViewSizeAndInvSize.xy;
float2 inv = View.ViewSizeAndInvSize.zw;
const float3 L = float3(0.299, 0.587, 0.114);
float sc = max(vs.y / 720.0, 1.0);
float2 o = inv * sc;
float3 c = SceneTextureLookup(ViewportUVToBufferUV(UV), 14, false).rgb;
float3 bD = 0.25 * (SceneTextureLookup(ViewportUVToBufferUV(UV + float2( o.x,  o.y)), 14, false).rgb
                  + SceneTextureLookup(ViewportUVToBufferUV(UV + float2(-o.x,  o.y)), 14, false).rgb
                  + SceneTextureLookup(ViewportUVToBufferUV(UV + float2( o.x, -o.y)), 14, false).rgb
                  + SceneTextureLookup(ViewportUVToBufferUV(UV + float2(-o.x, -o.y)), 14, false).rgb);
// A 720p recording shown on a bigger screen is a little soft.
c = lerp(c, lerp(c, bD, 0.35), Soft720 * saturate(sc - 1.0));
float Y = dot(c, L);
float Yb = dot(bD, L);
float detail = Y - Yb;
// 8x8 macroblocks at the recording's 720p.
float bs = 8.0 * sc;
float2 bc = (floor(UV * vs / bs) * bs + bs * 0.5) * inv;
float2 q = inv * bs * 0.25;
float3 b0 = SceneTextureLookup(ViewportUVToBufferUV(bc + float2( q.x,  q.y)), 14, false).rgb;
float3 b1 = SceneTextureLookup(ViewportUVToBufferUV(bc + float2(-q.x,  q.y)), 14, false).rgb;
float3 b2 = SceneTextureLookup(ViewportUVToBufferUV(bc + float2( q.x, -q.y)), 14, false).rgb;
float3 b3 = SceneTextureLookup(ViewportUVToBufferUV(bc + float2(-q.x, -q.y)), 14, false).rgb;
float3 bm = 0.25 * (b0 + b1 + b2 + b3);
float Ybk = dot(bm, L);
// 2026-12-08 (player feedback "smoke looks pixelated"): a block that holds a visible gradient (faint smoke, a light's
// falloff) is no longer pulled to one flat value. An encoder spends its few bits on exactly those low-frequency
// gradients; the steps it leaves are in near-flat dark areas, which is where the blocking stays.
float4 bl = float4(dot(b0, L), dot(b1, L), dot(b2, L), dot(b3, L));
float bspread = max(max(bl.x, bl.y), max(bl.z, bl.w)) - min(min(bl.x, bl.y), min(bl.z, bl.w));
float gate = 1.0 - smoothstep(0.003, 0.015, bspread);
float dark = 1.0 - smoothstep(0.08, 0.45, Yb);
float flatness = 1.0 - saturate(abs(detail) * 20.0);
float mot = saturate(Motion) * MotionStarve;
// Encoder smear: the fine detail goes first where it is dark and flat, and everywhere in fast motion.
float starve = saturate(Smear * (0.3 + 0.7 * dark) * (0.4 + 0.6 * flatness) + mot * 0.6);
float Yq = Yb + detail * (1.0 - starve);
// Dark, nearly flat areas lose what is left of their texture: the encoder keeps only soft patches there.
float3 wide = 0.0;
for (int wi = 0; wi < 8; wi++)
{
    float wa = wi * 2.39996 + 0.6;
    wide += SceneTextureLookup(ViewportUVToBufferUV(UV + float2(cos(wa), sin(wa)) * sqrt((wi + 0.5) / 8.0) * 5.0 * o), 14, false).rgb;
}
wide *= 0.125;
float Yw = dot(wide, L);
float mush = saturate(Smear * 1.3) * (1.0 - smoothstep(0.05, 0.22, Yw)) * (1.0 - smoothstep(0.02, 0.07, abs(Yb - Yw)));
Yq = lerp(Yq, Yw, mush);
// Blocking: a pull toward the block's average leaves faint 8x8 steps in dark gradients.
float blk = saturate(Blocking * dark * flatness + mot * 0.3) * gate;
Yq = lerp(Yq, Ybk, blk * 0.5);
// Colour at half resolution (4:2:0), smeared with the blocks too.
float2 cq = (floor(UV * vs / (2.0 * sc)) * (2.0 * sc) + sc) * inv;
float3 cc = lerp(c, SceneTextureLookup(ViewportUVToBufferUV(cq), 14, false).rgb, Chroma420);
cc = lerp(cc, bm, blk * 0.5);
cc = lerp(cc, wide, mush);
float Ycc = dot(cc, L);
float Cb = (cc.b - Ycc) * 0.564 * (1.0 - Desaturate);
float Cr = (cc.r - Ycc) * 0.713 * (1.0 - Desaturate);
// Exposure gain: ~0 in the lit range (EV ~7), 1 in the dark (EV ~0). Noise and the night cast grow with it.
float gain = saturate((log2(max(EA, 1e-6)) + 7.0) / 7.0);
float nMul = max(0.5, 1.0 + NoiseGainScale * (2.0 * gain - 0.4)) * (1.0 + NightNoise * gain * gain);
// Shadows just above black are lifted before the noise goes in; black and the mid tones stay (slope 1 + ShadowLift at 0).
Yq += ShadowLift * Yq * exp(-Yq * Yq / (2.0 * 0.07 * 0.07));
float2 pix = UV * vs / sc;
uint fr = uint(FrameTime * 30.0);    // a 30 fps recording
float key = FrameTime * 9.0;
uint2 ipix = uint2(pix);
float3 h1 = ns.H(uint3(ipix, fr));
// Luma grain: one part per-pixel, one part about 2 px wide; in the dark the encoder leaves mostly soft patches.
float fine = (h1.x + h1.y) * 0.55 + ns.Smooth(pix / 2.3, fr + 7919u).x * 1.2;
float patchy = ns.Blotch(pix / 6.0, key, 101u).x * 1.6 + ns.Blotch(pix / 17.0, key * 0.6, 5003u).y * 1.2;
float n = lerp(fine, 0.45 * fine + 0.45 * patchy, dark);
float sigma = lerp(NoiseShadow, NoiseMid, smoothstep(0.06, 0.3, Yq)) * (1.0 - smoothstep(0.55, 0.9, Yq)) / 255.0 * nMul;
Yq += n * sigma;
// Colour noise: soft blotches 10-30 px wide, never per pixel.
float2 cn = ns.Blotch(pix / 11.0, key * 0.8, 20011u).xy * 1.5 + ns.Blotch(pix / 29.0, key * 0.4, 40009u).xy * 1.5;
Cb += cn.x * sigma * ChromaNoise;
Cr += cn.y * sigma * ChromaNoise;
// Night: a faint magenta cast in the shadows (cheap sensors' dark-level offset in red and blue: real night chest-cam
// footage). Negative NightTint gives the older green-cyan street-light cast instead.
float tint = NightTint * gain * (1.0 - smoothstep(0.0, 0.35, Yq));
Cb += 0.012 * tint;
Cr += 0.014 * tint;
// Highlights roll off so few pixels clip (saturated light sources still do).
// Continuous highlight shoulder. Unit slope at the knee and no hard branch
// back to the uncompressed signal at 0.995. Keep the existing sensor floor.
float k = saturate(Knee);
float aboveKnee = max(0.0, Yq - k);
float shoulder = aboveKnee / (1.0 + 0.11 * aboveKnee / max(1.0 - k, 0.001));
Yq = min(Yq, k) + shoulder;
// Lifted black floor.
float fl = BlackFloor / 255.0;
Yq = fl + max(Yq, 0.0) * (1.0 - fl);
// The burned-in text goes in before the encoder: slightly soft, a thin dark edge, a little ringing round it.
// OverlayTex is the top right 640x96 of a 1280x720 frame (LFBodycamHUD): red = edge and text, green = text.
float2 op = float2((1.0 - UV.x) * 720.0 * vs.x * inv.y, UV.y * 720.0);
if (OverlayOn > 0.5 && op.x < 639.0 && op.y < 95.0)
{
    float2 ouv = float2(640.0 - op.x, op.y) / float2(640.0, 96.0);
    float2 od = float2(0.75 / 640.0, 0.75 / 96.0);
    float2 t0 = Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv, 0).rg;
    float2 t1 = 0.25 * (Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv + float2(od.x, 0), 0).rg
                      + Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv - float2(od.x, 0), 0).rg
                      + Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv + float2(0, od.y), 0).rg
                      + Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv - float2(0, od.y), 0).rg);
    float2 t2 = 0.25 * (Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv + 4.0 * od, 0).rg
                      + Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv - 4.0 * od, 0).rg
                      + Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv + float2(4.0, -4.0) * od, 0).rg
                      + Texture2DSampleLevel(OverlayTex, OverlayTexSampler, ouv + float2(-4.0, 4.0) * od, 0).rg);
    float2 tx = saturate(lerp(t0, t1, 0.55));
    float ring = saturate(t2.x) * (1.0 - tx.x);
    Yq += ring * ns.Blotch(pix / 2.5, key, 60013u).x * 0.05;
    Yq = lerp(Yq, 0.045, tx.x);
    Yq = lerp(Yq, 0.91 + 0.03 * ns.Blotch(pix / 4.0, key * 0.5, 70001u).x, tx.y);
    Cb *= 1.0 - 0.9 * tx.x;
    Cr *= 1.0 - 0.9 * tx.x;
}
float3 o3;
o3.r = Yq + Cr / 0.713;
o3.b = Yq + Cb / 0.564;
o3.g = (Yq - 0.299 * o3.r - 0.114 * o3.b) / 0.587;
return saturate(o3);
"""

FOOTAGE_PARAMS = {
    "Soft720": 1.0, "Smear": 0.55, "Blocking": 0.3, "Motion": 0.0, "MotionStarve": 1.0, "Chroma420": 1.0,
    "NoiseShadow": 1.6, "NoiseMid": 1.0, "ChromaNoise": 0.5, "NoiseGainScale": 1.0, "ShadowLift": 0.8, "OverlayOn": 0.0,
    "BlackFloor": 10.0, "Knee": 0.8, "Desaturate": 0.3, "NightTint": 0.5, "NightNoise": 0.35,
}


def build_footage_material():
    path = f"{FOLDER}/{FOOTAGE_NAME}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(FOOTAGE_NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    mat.set_editor_property("blendable_priority", 10)   # after the lens pass (priority 0)

    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", FOOTAGE_HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "FootageLook")
    names = ["UV", "FrameTime", "SceneDummy", "EA", "OverlayTex"] + list(FOOTAGE_PARAMS.keys())
    inputs = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)
    screen = MEL.create_material_expression(mat, unreal.MaterialExpressionScreenPosition, -700, -300)
    MEL.connect_material_expressions(screen, "ViewportUV", custom, "UV")
    time = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -700, -200)
    MEL.connect_material_expressions(time, "", custom, "FrameTime")
    scene = MEL.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -700, -100)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    mask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, -100)
    mask.set_editor_property("r", True)
    MEL.connect_material_expressions(scene, "Color", mask, "")
    MEL.connect_material_expressions(mask, "", custom, "SceneDummy")
    ea = MEL.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptation, -700, 0)
    MEL.connect_material_expressions(ea, "", custom, "EA")
    over = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -1000, 0)
    over.set_editor_property("parameter_name", "OverlayTex")
    over.set_editor_property("texture", EAL.load_asset("/Engine/EngineResources/Black"))
    MEL.connect_material_expressions(over, "", custom, "OverlayTex")
    y = 100
    for name, default in FOOTAGE_PARAMS.items():
        p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        p.set_editor_property("group", "Footage")
        MEL.connect_material_expressions(p, "", custom, name)
        y += 80
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"LIVE FEED: built {path}")
    return mat


LAMP_NAME = "M_BodycamLampBoost"
LAMP_HLSL = r"""
// Runs just before the convolution bloom. UE 5.8 ignores the old BloomConvolutionPreFilter settings, so bare lamps
// (more than LampMin times over white) get the light a real lamp has here; everything else passes through.
float e = max(EA, 1e-6);
float x = max(max(C.r, C.g), C.b) * e;
float y = min(x > LampMin ? x + (x - LampMin) * LampBoost : x, max(LampMax, 1.0));
return x > 1e-4 ? C * (y / x) : C;
"""


def build_lamp_material():
    path = f"{FOLDER}/{LAMP_NAME}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(LAMP_NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_BLOOM)
    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", LAMP_HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "LampBoost")
    params = {"LampMin": 6.0, "LampMax": 600.0, "LampBoost": 40.0}
    inputs = []
    for n in ["C", "EA"] + list(params):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)
    scene = MEL.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -700, -100)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    mask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, -100)
    for ch in "rgb":
        mask.set_editor_property(ch, True)
    MEL.connect_material_expressions(scene, "Color", mask, "")
    MEL.connect_material_expressions(mask, "", custom, "C")
    ea = MEL.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptation, -700, 0)
    MEL.connect_material_expressions(ea, "", custom, "EA")
    for i, (name, default) in enumerate(params.items()):
        p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 100 + 80 * i)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        MEL.connect_material_expressions(p, "", custom, name)
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"LIVE FEED: built {path}")
    return mat


WEAPON_FOLDER = "/Game/LiveFeed/Weapon"
FLAME_NAME = "M_MuzzleFlame"


def build_flame_material():
    # Additive, unlit flame core for the muzzle flash mesh: hot centre, soft fading edge.
    if not EAL.does_directory_exist(WEAPON_FOLDER):
        EAL.make_directory(WEAPON_FOLDER)
    path = f"{WEAPON_FOLDER}/{FLAME_NAME}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(FLAME_NAME, WEAPON_FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", r"""
float facing = saturate(abs(dot(normalize(N), normalize(V))));
float core = pow(facing, 2.5);
float3 hot = float3(1.0, 0.82, 0.55);
float3 outer = float3(1.0, 0.42, 0.10);
return lerp(outer, hot, core) * core * Brightness * FlashIntensity;
""")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for n in ["N", "V", "Brightness", "FlashIntensity"]:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    custom.set_editor_property("inputs", ins)
    normal = MEL.create_material_expression(mat, unreal.MaterialExpressionPixelNormalWS, -700, -100)
    MEL.connect_material_expressions(normal, "", custom, "N")
    cam = MEL.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS, -700, 0)
    MEL.connect_material_expressions(cam, "", custom, "V")
    for i, (name, default) in enumerate([("Brightness", 30.0), ("FlashIntensity", 1.0)]):
        p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 100 + 80 * i)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        MEL.connect_material_expressions(p, "", custom, name)
    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"LIVE FEED: built {path}")


def ensure_folder():
    if not EAL.does_directory_exist(FOLDER):
        EAL.make_directory(FOLDER)


def build_material():
    path = f"{FOLDER}/{MAT_NAME}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(MAT_NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

    custom = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", LENS_HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "BodycamLens")

    names = ["UV", "FrameTime", "SceneDummy", "DepthDummy"] + list(PARAMS.keys())
    inputs = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)

    screen = MEL.create_material_expression(mat, unreal.MaterialExpressionScreenPosition, -700, -200)
    MEL.connect_material_expressions(screen, "ViewportUV", custom, "UV")

    time = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -700, -100)
    MEL.connect_material_expressions(time, "", custom, "FrameTime")

    # A SceneTexture node must exist in the graph for SceneTextureLookup to compile.
    scene = MEL.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -700, 0)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    mask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, 0)
    mask.set_editor_property("r", True)
    MEL.connect_material_expressions(scene, "Color", mask, "")
    MEL.connect_material_expressions(mask, "", custom, "SceneDummy")
    # And one for scene depth (the near-field blur reads it).
    depth = MEL.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -700, -300)
    depth.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    dmask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, -300)
    dmask.set_editor_property("r", True)
    MEL.connect_material_expressions(depth, "Color", dmask, "")
    MEL.connect_material_expressions(dmask, "", custom, "DepthDummy")

    y = 100
    for name, default in PARAMS.items():
        p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        p.set_editor_property("group", "Bodycam")
        MEL.connect_material_expressions(p, "", custom, name)
        y += 80

    MEL.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    unreal.log(f"LIVE FEED: built {path}")
    return mat


def find_asset(class_names, name_contains):
    # Keywords are in priority order: the first keyword with any match wins.
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    candidates = [d for d in reg.get_assets_by_path("/Game", recursive=True)
                  if str(d.asset_class_path.asset_name) in class_names]
    for k in name_contains:
        for data in candidates:
            if k.lower() in str(data.asset_name).lower():
                return data.get_asset()
    return None


def build_settings(mat):
    path = f"{FOLDER}/{DA_NAME}"
    if EAL.does_asset_exist(path):
        da = EAL.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.LFBodycamSettings)
        da = tools.create_asset(DA_NAME, FOLDER, unreal.LFBodycamSettings, factory)

    da.set_editor_property("lens_material", mat)

    if not da.get_editor_property("body_mesh"):
        body = find_asset(["SkeletalMesh"], ["SKM_Manny_Simple", "SKM_Manny", "SKM_Quinn"])
        if body:
            da.set_editor_property("body_mesh", body)
            unreal.log(f"LIVE FEED: body mesh = {body.get_path_name()}")
    if not da.get_editor_property("body_anim_class"):
        abp = find_asset(["AnimBlueprint"], ["ABP_Unarmed", "ABP_Manny", "ABP_Quinn"])
        if abp:
            da.set_editor_property("body_anim_class", abp.generated_class())
            unreal.log(f"LIVE FEED: anim = {abp.get_path_name()}")
    current_rifle = da.get_editor_property("rifle_mesh")
    if not current_rifle or "Pistol" in current_rifle.get_name():
        rifle = find_asset(["SkeletalMesh"], ["Rifle", "SKM_AR", "Pistol"])
        if rifle:
            da.set_editor_property("rifle_mesh", rifle)
            unreal.log(f"LIVE FEED: rifle = {rifle.get_path_name()}")

    kernel = build_streak_kernel()
    if kernel:
        da.set_editor_property("bloom_kernel", kernel)

    EAL.save_loaded_asset(da)
    unreal.log(f"LIVE FEED: saved {path}")


KERNEL_NAME = "T_BodycamStreakKernel"
KERNEL_SIZE = 1024


# How the kernel is stored: the centre pixel is the sharp image (value 1.0) and the streaks/glare
# around it add up to SCATTER_SUM (above 1 so the faint wide parts keep some 16-bit steps). UE scales that scatter by BloomConvolutionScatterDispersion
# (DA_Bodycam "Streak Scatter"), so the texture can hold the streaks at good 16-bit precision.
KERNEL_SCATTER_SUM = 12.0


def _write_png16_rgb(filename, size, values):
    """Writes a 16-bit RGB PNG with only the standard library (UE's Python has no PIL); values is row-major."""
    import struct
    import zlib
    rows = bytearray()
    for y in range(size):
        rows.append(0)  # filter: none
        for x in range(size):
            v = max(0, min(65535, int(values[y * size + x] * 65535.0 + 0.5)))
            rows += struct.pack(">HHH", v, v, v)

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(filename, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 16, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(rows), 6)))
        f.write(chunk(b"IEND", b""))


def build_streak_kernel():
    """Dirty-lens bloom kernel: sharp centre, round glow, and the long thin diagonal streak (lower left to upper right)
    that every street lamp has in the CPD night clips. At StreakSize 0.6 one texel is 0.75 px of a 1280-wide frame."""
    import math
    import os
    n = KERNEL_SIZE
    c = n // 2

    def ray(deg, length, w0, spread):
        # A streak both ways along `deg` (image up = positive), w0 texels wide at the light, widening along its length.
        ux, uy = math.cos(math.radians(deg)), -math.sin(math.radians(deg))

        def fn(dx, dy):
            along = abs(dx * ux + dy * uy)
            across = dx * uy - dy * ux
            w = w0 + spread * along
            q = across * across / (2.0 * w * w)
            return math.exp(-along / length) * math.exp(-q) * w0 / w if q < 20.0 else 0.0
        return fn

    def skirt(r0, p):
        return lambda dx, dy: 1.0 / (1.0 + ((dx * dx + dy * dy) / (r0 * r0)) ** p)

    # Each part is normalised to sum 1, then weighted by its share of the scatter energy.
    parts = [
        (0.52, ray(38.0, 106.0, 0.95, 0.003)),   # the streak
        (0.055, ray(43.0, 70.0, 1.5, 0.010)),    # a second smear beside it
        (0.025, ray(97.0, 45.0, 1.4, 0.006)),    # faint upright one
        (0.22, lambda dx, dy: math.exp(-(dx * dx + dy * dy) / (2.0 * 11.0 * 11.0))),   # round glow
        (0.18, skirt(26.0, 1.6)),                                                        # its soft skirt
    ]
    values = [0.0] * (n * n)
    for share, fn in parts:
        g = [fn(x - c, y - c) for y in range(n) for x in range(n)]
        g[c * n + c] = 0.0
        # Fade out before the texture's edge, or the glow shows a square.
        for y in range(n):
            for x in range(n):
                r = math.hypot(x - c, y - c) / c
                if r > 0.75:
                    g[y * n + x] *= max(0.0, (1.0 - r) / 0.25) if r < 1.0 else 0.0
        k = share * KERNEL_SCATTER_SUM / sum(g)
        for i, v in enumerate(g):
            values[i] += v * k
    values[c * n + c] = 1.0

    out_dir = os.path.join(unreal.Paths.project_saved_dir(), "LiveFeed")
    os.makedirs(out_dir, exist_ok=True)
    png = os.path.join(out_dir, KERNEL_NAME + ".png")
    _write_png16_rgb(png, n, values)

    kernel_path = f"{FOLDER}/{KERNEL_NAME}"

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", png)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", KERNEL_NAME)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])

    imported = list(task.get_editor_property("imported_object_paths") or [])
    tex = EAL.load_asset(kernel_path) if imported else None
    if not tex:
        unreal.log_error("LIVE FEED: streak kernel import failed")
        return None
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("never_stream", True)
    EAL.save_loaded_asset(tex)
    unreal.log(f"LIVE FEED: built {FOLDER}/{KERNEL_NAME}")
    return tex


ensure_folder()
build_flame_material()
build_footage_material()
build_lamp_material()
build_settings(build_material())
