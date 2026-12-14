# LIVE FEED - the Bluebird's surroundings (realism loop round 1, 2026-12-12): what Scripts/create_motel_map.py places
# outside the rooms, on the meshes and textures of Scripts/lf_props_exterior.py.
#   decals      human-scale, faint, dark marks that stay on the face they are meant for (R0-06, R0-31)
#   background  the road, street lamps, low buildings with lit windows and invented signs, poles and wires, trees, a
#               ridge, far town lights, passing cars, and the town's glow on the cloud, which is also the ambient (R0-11, R0-12)
#   lot lamps, wall packs, dumpster and so on
# setup(globals()) first: it borrows the map script's helpers (box, span, light, mi, rot ...).
import math
import random

import unreal

import lf_props_exterior as props

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
EXT = props.DEST
G = {}


def setup(g):
    G.update(g)


# ---------------------------------------------------------------------------------------------------------------
# Materials (rebuilt each run; small graphs round a custom node)
# ---------------------------------------------------------------------------------------------------------------
DECAL = r"""
float2 st = lerp(Cell.xy, Cell.zw, saturate(UV));
float4 t = Texture2DSample(Tex, TexSampler, st);
// The receiving face, from the scene depth: floor marks stay on floors, wall marks on walls, so nothing smears.
float3 n = normalize(cross(ddx(WP), ddy(WP)));
float keep = Up > 0.5 ? smoothstep(0.75, 0.92, abs(n.z)) : 1.0 - smoothstep(0.25, 0.5, abs(n.z));
return float4(t.rgb * Tint.rgb, saturate(t.a * Opacity * keep));
"""

SKY = r"""
struct S { float h(float2 c) { return frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453); }
 float n(float2 p) { float2 i = floor(p), f = frac(p); f = f*f*(3-2*f);
  return lerp(lerp(h(i), h(i+float2(1,0)), f.x), lerp(h(i+float2(0,1)), h(i+float2(1,1)), f.x), f.y); } };
S s;
// Low rain cloud lit from below by a town to the south-east: strongest and warmest low down on that side.
float3 d = normalize(WP - float3(800, -600, 100));
float el = max(d.z, 0.0);
float2 a = d.xy / max(length(d.xy), 1e-3);
float town = pow(saturate(dot(a, float2(0.47, -0.88)) * 0.5 + 0.5), 3.0);
float2 p = d.xy / (el + 0.16) * 1.1 + Time * float2(0.006, 0.003);
float c = s.n(p) * 0.5 + s.n(p * 2.3 + 4.1) * 0.3 + s.n(p * 5.1 + 9.2) * 0.2;
float low = exp(-el * 5.5);
float3 col = Horizon.rgb * low * lerp(0.28, 1.0, town) + Zenith.rgb * lerp(0.7, 1.3, town);
return col * lerp(0.62, 1.45, smoothstep(0.25, 0.75, c)) * Level;
"""

TUBE = r"""
// A T8 tube: its ends are darkened by age and glow orange when the arc is weak; as it dies the middle goes first.
float u = abs(UV.x) / 0.594;
float lvl = saturate(Level);
float fill = saturate(lvl * 1.5 - (1.0 - lvl) * (1.0 - u * u) * 0.9);
float ends = smoothstep(0.80, 1.0, u);
float3 c = Color.rgb * fill * lerp(1.0, 0.45, ends);
c += float3(1.0, 0.36, 0.10) * ends * 0.16 * (1.0 - lvl);
return c * Base;
"""


def _node(m, cls, **kw):
    e = MEL.create_material_expression(m, cls, 0, 0)
    for k, v in kw.items():
        e.set_editor_property(k, v)
    return e


def _custom(m, code, ins, out):
    c = _node(m, unreal.MaterialExpressionCustom, code=code, output_type=out)
    ci = []
    for n in ins:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ci.append(i)
    c.set_editor_property("inputs", ci)
    for n, (src, pin) in ins.items():
        if not MEL.connect_material_expressions(src, pin, c, n):
            raise RuntimeError(f"EXTERIOR: {m.get_name()}: no link for {n}")
    return c


def _scalar(m, name, v):
    return _node(m, unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=float(v))


def _vector(m, name, v):
    return _node(m, unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*v))


def _rgba(m, name, v):
    e, a = _vector(m, name, v), _node(m, unreal.MaterialExpressionAppendVector)
    MEL.connect_material_expressions(e, "", a, "A")
    MEL.connect_material_expressions(e, "A", a, "B")
    return a


def _mask(m, src, ch):
    e = _node(m, unreal.MaterialExpressionComponentMask, **{c: c in ch for c in "rgba"})
    MEL.connect_material_expressions(src, "", e, "")
    return e


def _new(name, **kw):
    path = f"{EXT}/{name}"
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, EXT, unreal.Material, unreal.MaterialFactoryNew())
    for k, v in kw.items():
        m.set_editor_property(k, v)
    return m


def _done(m):
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    return m


F1, F3, F4 = (getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT%d" % i) for i in (1, 3, 4))
MP = unreal.MaterialProperty
MATS = {}


def build_materials():
    out = MEL.connect_material_property
    m = _new("M_ExtDecal", material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    tex = _node(m, unreal.MaterialExpressionTextureObjectParameter, parameter_name="Atlas", texture=props.texture("T_Ext_Decals"))
    c = _custom(m, DECAL, {"UV": (_node(m, unreal.MaterialExpressionTextureCoordinate), ""), "Tex": (tex, ""),
                           "WP": (_node(m, unreal.MaterialExpressionWorldPosition), ""), "Cell": (_rgba(m, "Cell", (0, 0, 1, 1)), ""),
                           "Tint": (_vector(m, "Tint", (1, 1, 1, 1)), ""), "Opacity": (_scalar(m, "Opacity", 0.2), ""),
                           "Up": (_scalar(m, "FloorOnly", 1), "")}, F4)
    out(_mask(m, c, "rgb"), "", MP.MP_BASE_COLOR)
    out(_mask(m, c, "a"), "", MP.MP_OPACITY)
    out(_scalar(m, "Roughness", 0.6), "", MP.MP_ROUGHNESS)
    MATS["decal"] = _done(m)

    m = _new("M_ExtSky", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
    c = _custom(m, SKY, {"WP": (_node(m, unreal.MaterialExpressionWorldPosition), ""), "Time": (_node(m, unreal.MaterialExpressionTime), ""),
                         "Horizon": (_vector(m, "Horizon", (0.62, 0.37, 0.22, 1)), ""),
                         "Zenith": (_vector(m, "Zenith", (0.115, 0.098, 0.115, 1)), ""), "Level": (_scalar(m, "Level", 1.0), "")}, F3)
    out(c, "", MP.MP_EMISSIVE_COLOR)
    MATS["sky"] = _done(m)

    m = _new("M_MotelTube")
    c = _custom(m, TUBE, {"UV": (_node(m, unreal.MaterialExpressionTextureCoordinate), ""), "Color": (_vector(m, "Color", (0.8, 1, 0.75, 1)), ""),
                          "Base": (_scalar(m, "Bright", 60.0), ""), "Level": (_scalar(m, "Level", 1.0), "")}, F3)
    out(c, "", MP.MP_EMISSIVE_COLOR)
    out(_vector(m, "Glass", (0.5, 0.5, 0.48, 1)), "", MP.MP_BASE_COLOR)
    out(_scalar(m, "Roughness", 0.2), "", MP.MP_ROUGHNESS)
    MATS["tube"] = _done(m)

    # A number plate: the City Sample plate UVs sit in one tile of their own atlas, so wrap to 0-1 and pick a cell.
    m = _new("M_ExtPlate_SheetMetal")
    tex = _node(m, unreal.MaterialExpressionTextureObjectParameter, parameter_name="Atlas", texture=props.texture("T_Ext_Plates"))
    c = _custom(m, "return Texture2DSampleLevel(Tex, TexSampler, lerp(Cell.xy, Cell.zw, frac(UV)), 0).rgb;",
                {"UV": (_node(m, unreal.MaterialExpressionTextureCoordinate), ""), "Tex": (tex, ""), "Cell": (_rgba(m, "Cell", (0, 0, .5, .5)), "")}, F3)
    out(c, "", MP.MP_BASE_COLOR)
    out(_scalar(m, "Roughness", 0.35), "", MP.MP_ROUGHNESS)
    MATS["plate"] = _done(m)

    m = _new("M_ExtFoliage", two_sided=True)
    out(_vector(m, "Tint", (0.035, 0.042, 0.02, 1)), "", MP.MP_BASE_COLOR)
    out(_scalar(m, "Roughness", 0.55), "", MP.MP_ROUGHNESS)
    MATS["leaf"] = _done(m)


# ---------------------------------------------------------------------------------------------------------------
def put(label, mesh, mat, loc, yaw=0.0, scale=1.0, pitch=0.0, roll=0.0, shadow=True, collide="none", tags=None, glow=False):
    """One exterior mesh as an actor. glow: a light's own face, kept out of Lumen (the light actor does the lighting)."""
    sm = props.mesh(mesh, collide)
    a = G["actors"].spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), G["rot"](yaw=yaw, pitch=pitch, roll=roll))
    a.set_actor_label(label)
    s = scale if isinstance(scale, (tuple, list)) else (scale,) * 3
    a.set_actor_scale3d(unreal.Vector(*s))
    c = a.static_mesh_component
    c.set_static_mesh(sm)
    c.set_material(0, mat)
    c.set_cast_shadow(shadow and not glow)
    if collide == "none":
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if glow:
        c.set_editor_property("affect_dynamic_indirect_lighting", False)
        c.set_editor_property("visible_in_ray_tracing", False)
    if tags:
        a.tags = [unreal.Name(t) for t in tags]
    G["N_ACTORS"][0] += 1
    return a


def surf(name, rgb, rough, **sc):
    """A plain, world-aligned instance of the motel's surface master (grime, streaks, wet)."""
    s = {"NormalStrength": 0.0, "RoughnessMul": rough, "Variation": 0.12}
    s.update(sc)
    return G["mi"](G["asset"](f"{G['MOTEL']}/M_MotelSurface"), name, s, {"Tint": rgb})


def glow(name, color, nits):
    return G["mi"](G["GLOW"], name, {"Emissive": nits}, {"Color": color})


PRINT, PRINT2, SCUFF, SPILL = (0, 0), (1, 0), (2, 0), (3, 0)
GUM, OIL, CRACK, TYRE = (0, 1), (1, 1), (2, 1), (3, 1)
RUST, RUST_THIN, WATER, KICK = (0, 2), (1, 2), (2, 2), (3, 2)
HAND, MINERAL, MOULD, DIRT = (0, 3), (1, 3), (2, 3), (3, 3)


def mark(label, loc, cell, w, h, opacity, yaw=0.0, floor=True, rough=0.6, depth=3.0):
    """A decal w x h cm (full size). Floor marks project down; wall marks project along yaw (into the wall)."""
    op = round(opacity / 0.05) * 0.05
    c = (cell[0] / 4 + 0.004, cell[1] / 4 + 0.004, (cell[0] + 1) / 4 - 0.004, (cell[1] + 1) / 4 - 0.004)
    m = G["mi"](MATS["decal"], f"MI_ExtDecal_{cell[0]}{cell[1]}_{round(op * 100)}_{int(floor)}_{int(rough * 100)}",
                {"Opacity": op, "FloorOnly": 1.0 if floor else 0.0, "Roughness": rough}, {"Cell": c})
    r = G["rot"](pitch=-90, yaw=yaw) if floor else G["rot"](yaw=yaw)
    a = G["actors"].spawn_actor_from_class(unreal.DecalActor, unreal.Vector(*loc), r)
    a.set_actor_label(label)
    d = a.get_component_by_class(unreal.DecalComponent)
    d.set_decal_material(m)
    d.set_editor_property("decal_size", unreal.Vector(depth, w / 2.0, h / 2.0))
    d.set_editor_property("fade_screen_size", 0.004)
    return a


def floor_marks():
    """The walkways, the stair and the lot: a few trails of wet, half-gone prints, scuffs at the doors, spills, gum."""
    g = random.Random(1205)
    # (x0, y0) to (x1, y1) and height of each walkway strip
    strips = (("Low", (20, -95), (1400, -95), 15.0), ("Up", (20, -95), (1400, -95), 301.5),
              ("LowB", (1510, -200), (1510, -790), 15.0), ("UpB", (1510, -200), (1510, -790), 301.5))
    n = 0
    for tag, p0, p1, z in strips:
        L = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
        ux, uy = (p1[0] - p0[0]) / L, (p1[1] - p0[1]) / L
        heading = math.degrees(math.atan2(uy, ux))
        at = lambda s, o: (p0[0] + ux * s - uy * o, p0[1] + uy * s + ux * o, z)
        for _ in range(2 if L > 1000 else 1):                      # a trail: 5-8 prints, 62 cm apart, fading out
            s, o, d = g.uniform(0, L - 400), g.uniform(-25, 25), g.choice((1, -1))
            steps = g.randint(5, 8)
            for k in range(steps):
                side = 1 if k % 2 else -1
                mark(f"Print_{tag}_{n}", at(s + d * 62 * k, o + side * 9 + g.uniform(-2, 2)), PRINT if k < 3 else PRINT2, 31, 31,
                     0.25 - 0.15 * k / steps, yaw=heading + (90 if d > 0 else -90) + side * 6 + g.uniform(-4, 4), rough=0.35)
                n += 1
        for s in range(90, int(L), 200):                           # traffic wear at the doors
            mark(f"Scuff_{tag}_{n}", at(s + g.uniform(-30, 30), g.uniform(20, 60)), g.choice((SCUFF, DIRT, SCUFF)), g.uniform(35, 70),
                 g.uniform(25, 50), g.choice((0.15, 0.2)), yaw=g.uniform(0, 360))
            n += 1
        for s in range(40, int(L), 260):
            cell, w, op = g.choice(((SPILL, 34, 0.2), (GUM, 60, 0.4), (GUM, 70, 0.35), (OIL, 28, 0.2), (MINERAL, 70, 0.1), (SPILL, 22, 0.25)))
            w *= g.uniform(0.75, 1.3)
            mark(f"Spot_{tag}_{n}", at(s + g.uniform(-60, 60), g.uniform(-60, 60)), cell, w, w * g.uniform(0.8, 1.0), op, yaw=g.uniform(0, 360))
            n += 1
        for s in (L * 0.31, L * 0.78):
            mark(f"Crack_{tag}_{n}", at(s, 10), CRACK, 150, 110, 0.45, yaw=g.uniform(0, 360))
            n += 1
    for i, x in enumerate((-200, 100, 400, 700, 1000, 1300, 1600)):   # oil under each stall, tyre marks
        mark(f"Oil_{i}", (x + 150 + g.uniform(-25, 25), -640 + g.uniform(-60, 60), 0), OIL, g.uniform(60, 110), g.uniform(50, 90), 0.45,
             yaw=g.uniform(0, 360), rough=0.3)
    for i, (x, y, yaw) in enumerate(((320, -1500, 25), (900, -1900, 70), (1500, -1300, 10), (-400, -1900, 100))):
        mark(f"Tyre_{i}", (x, y, 0), TYRE, 70, 300, 0.25, yaw=yaw)


# ---------------------------------------------------------------------------------------------------------------
SODIUM = (1.0, 0.62, 0.28)
LED = (0.86, 0.93, 1.0)
LAMP_NITS = 12000.0     # a 400 W high-pressure sodium refractor is in the tens of thousands of cd/m2


def lot_lamp(i, x, y, yaw, steel, concrete, flicker=False, ies=None):
    put(f"Lamp_Pole_{i}", "SM_LotLamp", steel, (x, y, 0), yaw, collide="complex")
    put(f"Lamp_Base_{i}", "SM_LotLamp_Base", concrete, (x, y, 0), yaw, collide="complex")
    tags = ["Flicker", f"G{700 + i}"] if flicker else []
    put(f"Lamp_Head_{i}", "SM_LotLamp_Lens", glow("MI_ExtGlow_SodiumLamp", SODIUM, LAMP_NITS), (x, y, 0), yaw, glow=True, tags=tags)
    a = math.radians(yaw + 90)
    p = dict(outer_cone_angle=80.0, inner_cone_angle=30.0, source_radius=12.0, volumetric_scattering_intensity=1.5)
    if ies:
        p["ies_texture"] = ies
    G["light"](unreal.SpotLight, f"Sodium_{i}", (x + math.cos(a) * 125, y + math.sin(a) * 125, 797), G["rot"](pitch=-90, yaw=yaw),
               lumens=48000.0, color=SODIUM, radius=4200.0, tags=tags + ["RainLight"], **p)


def wall_pack(label, loc, yaw, lumens, color, kind, housing, radius=1500.0, shadows=True):
    """yaw as the facades': the wall runs along local X, the light throws along local -Y and down."""
    put(label, "SM_WallPack", housing, loc, yaw)
    put(label + "_Lens", "SM_WallPack_Lens", glow("MI_ExtGlow_Pack" + kind, color, 5000.0), loc, yaw, glow=True)
    a = math.radians(yaw - 90)
    G["light"](unreal.SpotLight, label + "_Light", (loc[0] + math.cos(a) * 24, loc[1] + math.sin(a) * 24, loc[2] - 8),
               G["rot"](pitch=-48, yaw=yaw - 90), lumens=lumens, color=color, radius=radius, shadows=shadows, outer_cone_angle=82.0,
               inner_cone_angle=25.0, source_radius=10.0, tags=["RainLight"])


def lights(steel, concrete, ies=None):
    lot_lamp(0, -150, -1350, 0, steel, concrete, ies=ies)
    lot_lamp(1, 1150, -1700, 0, steel, concrete, flicker=True, ies=ies)
    lot_lamp(2, 2700, -600, 0, steel, concrete, ies=ies)
    housing = surf("MI_Ext_SheetMetal_Fixture", (0.10, 0.095, 0.085), 0.5, Streaks=0.6, Grime=0.5, Wet=0.4)
    # The stair had one caged bulb at its head: a pack on the block wall lights the flight; one on the south gable
    # lights the dumpster corner and the van, one on the parapet over the stalls the cars' roofs and tails.
    wall_pack("Pack_Stair", (-235, -20, 372), 0, 2600.0, (1.0, 0.86, 0.66), "Warm", housing, 1100.0)
    wall_pack("Pack_South", (2010, -820, 520), 0, 7000.0, LED, "Cool", housing, 2200.0)
    wall_pack("Pack_LotA", (330, -187, 606), 0, 6000.0, (1.0, 0.80, 0.55), "Amber", housing, 1900.0)
    wall_pack("Pack_LotB", (1050, -187, 606), 0, 6000.0, (1.0, 0.80, 0.55), "Amber", housing, 1900.0)


def background(asphalt, concrete, wood, steel):
    """Everything past the lot. Y -2800 is the lot's front edge; the road runs along X."""
    span, actors, rot = G["span"], G["actors"], G["rot"]
    r = random.Random(88)
    # Scanned trail and rocks, dark and only damp (E2-11: the asphalt here shone like snow). Textures: fix_round2_env1.py.
    ph = lambda n, p: EAL.load_asset(f"/Game/Textures4K/PH_{n}/{n}_{p}_4k")
    dirt = G["mi"](asphalt, "MI_Ext_Ground_Dirt", {"Puddle": 0.06, "PuddleScaleCm": 900, "Wet": 0.25, "Saturation": 0.85, "TileCm": 310, "Tile2Cm": 470, "Mix": 0.45},
                   {"Tint": (0.26, 0.225, 0.20)}, {k + s: ph(n, p) for s, n in (("A", "rocky_trail"), ("B", "rocks_ground_02")) for k, p in (("BaseColor", "diffuse"), ("Normal", "nor_dx"), ("ORM", "arm"))}
                   if EAL.does_asset_exist("/Game/Textures4K/PH_rocky_trail/rocky_trail_diffuse_4k") else None)
    road = G["mi"](asphalt, "MI_Ext_Ground_Road", {"Puddle": 0.30, "PuddleScaleCm": 700, "TileCm": 500}, {"Tint": (0.85, 0.85, 0.88)})
    paint = surf("MI_Ext_RoadPaint", (0.42, 0.41, 0.36), 0.5, Wet=1.0, Variation=0.5)
    yellow = surf("MI_Ext_RoadPaintYellow", (0.42, 0.29, 0.05), 0.5, Wet=1.0, Variation=0.5)
    span("Ground", -42000, -42000, -60, 42000, 42000, -7, dirt, shadow=False)
    span("Road", -30000, -3900, -20, 30000, -3000, -3, road, shadow=False)
    for s, y in (("N", -2990), ("S", -3925)):
        span(f"Kerb_{s}_W", -9000, y, -10, (250 if s == "N" else 9000), y + 16, 11, concrete, shadow=False)
        if s == "N":
            span("Kerb_N_E", 1050, y, -10, 9000, y + 16, 11, concrete, shadow=False)   # the gap is the drive
    span("Walk_N_W", -9000, -2974, -10, 200, -2840, 10, concrete, shadow=False)
    span("Walk_N_E", 1100, -2974, -10, 9000, -2840, 10, concrete, shadow=False)
    span("Drive", 200, -3000, -10, 1100, -2800, 0, asphalt, shadow=False)
    for y in (-3458, -3442):
        span(f"Road_Centre_{-y}", -30000, y - 5, -3, 30000, y + 5, -2.4, yellow, shadow=False, collide=False)
    for y in (-3060, -3840):
        span(f"Road_Edge_{-y}", -30000, y - 5, -3, 30000, y + 5, -2.4, paint, shadow=False, collide=False)

    # street lamps along the far side: the near ones carry a real light, all of them a bright head
    sodium, led = glow("MI_ExtGlow_SodiumFar", SODIUM, 9000.0), glow("MI_ExtGlow_LedFar", LED, 9000.0)
    for i, x in enumerate(range(-11000, 12001, 2900)):
        warm = i % 4 != 2
        put(f"Street_{i}", "SM_StreetLamp", steel, (x, -4010, -5), 0, shadow=False)
        put(f"Street_{i}_Lens", "SM_StreetLamp_Lens", sodium if warm else led, (x, -4010, -5), 0, glow=True)
        if abs(x - 800) < 7500:
            G["light"](unreal.SpotLight, f"Street_{i}_Light", (x, -3770, 905), rot(pitch=-90), lumens=30000.0, color=SODIUM if warm else LED,
                       radius=3000.0, shadows=False, outer_cone_angle=80.0, inner_cone_angle=30.0, source_radius=12.0,
                       volumetric_scattering_intensity=0.8)

    # low buildings across the road, facing the motel
    stucco = surf("MI_Ext_FarStucco", (0.30, 0.27, 0.22), 0.8, Streaks=0.8, Grime=0.8, Wet=0.3)
    brick = surf("MI_Ext_FarBrick", (0.20, 0.11, 0.08), 0.85, Streaks=0.6, Grime=0.8, Wet=0.3, Variation=0.25)
    grey = surf("MI_Ext_FarBlock", (0.22, 0.22, 0.21), 0.8, Streaks=0.8, Grime=0.8, Wet=0.3)
    pane = surf("MI_Ext_FarGlassDark", (0.015, 0.016, 0.018), 0.08, Variation=0.0)
    warm = glow("MI_ExtGlow_WinWarm", (1.0, 0.62, 0.30), 9.0)
    cool = glow("MI_ExtGlow_WinCool", (0.80, 0.95, 1.0), 22.0)
    blds = (("Bld_Gas", (-1500, -4700), 0, grey, cool, "gas", (-560, 260, 620), (460, 230), 40.0),
            ("Bld_Diner", (2500, -4800), 4, stucco, warm, "diner", (0, 30, 560), (560, 280), 40.0),
            ("Bld_Shops", (5900, -4900), -3, brick, warm, "pawn", (-600, 14, 640), (520, 130), 14.0),
            ("Bld_House", (-4700, -5300), 8, stucco, warm, None, None, None, 0),
            ("Bld_House", (-7000, -5100), -12, grey, warm, None, None, None, 0),
            ("Bld_Shops", (9800, -5400), 6, grey, cool, "store", (500, 14, 660), (620, 160), 14.0),
            ("Bld_Diner", (-9800, -5200), -5, brick, warm, None, None, None, 0))
    panel = G["PANEL_MAT"]
    for i, (n, (x, y), yaw, wm, lit, sign, off, size, nits) in enumerate(blds):
        for part, m in (("", wm), ("_Dark", pane), ("_Lit", lit)):
            put(f"Far_{i}{part}", f"SM_{n}{part}", m, (x, y, -7), yaw, shadow=False)
        if sign:
            c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
            sm = G["mi"](panel, f"MI_ExtSign_{sign}", {"Glow": nits, "Roughness": 0.5}, {"Cell": props.SIGN_CELLS[sign]},
                         {"Atlas": props.texture("T_Ext_Signs")})
            G["box"](f"Far_{i}_Sign", (x + off[0] * c - off[1] * s, y + off[0] * s + off[1] * c, off[2]), (size[0], 20, size[1]), sm,
                     r=rot(yaw=yaw + 180), shadow=False, collide=False)
            if sign == "gas":
                G["box"](f"Far_{i}_SignPole", (x + off[0] * c - off[1] * s, y + off[0] * s + off[1] * c, 250), (30, 30, 520), steel, shadow=False)
    G["light"](unreal.RectLight, "Gas_Canopy", (-1500, -4560, 320), rot(pitch=-90), lumens=26000.0, color=(0.9, 0.97, 1.0), radius=2200.0,
               shadows=False, source_width=800.0, source_height=200.0)

    # poles and wires on the near side of the road, trees and scrub
    for i in range(-4, 6):
        x = 350 + props.SPAN * i
        put(f"Pole_{i}", "SM_UtilityPole", wood, (x, -4120, -5), 0, shadow=False)
        put(f"Pole_{i}_Fit", "SM_UtilityPole_Fittings", steel, (x, -4120, -5), 0, shadow=False)
        if i < 5:
            put(f"Wires_{i}", "SM_Wires", G["RUBBER"], (x, -4120, -5), 0, shadow=False)
    bark = surf("MI_Ext_Wood_Bark", (0.07, 0.055, 0.04), 0.9)
    leaf = MATS["leaf"]
    spots = [(x + r.uniform(-260, 260), -6300 + r.uniform(-700, 500)) for x in range(-11000, 12500, 900)]
    spots += [(-2500 + r.uniform(-500, 100), y) for y in range(-2300, 2600, 950)] + [(3900 + r.uniform(-150, 600), y) for y in range(-2200, 2600, 900)]
    spots += [(x + r.uniform(-200, 200), 2000 + r.uniform(-200, 700)) for x in range(-1800, 3800, 800)]
    spots += [(600, -4350), (4300, -4400), (-3000, -4450)]
    for i, (x, y) in enumerate(spots):
        k, s, yaw = r.randrange(3), r.uniform(0.75, 1.35), r.uniform(0, 360)
        put(f"Tree_{i}", f"SM_Tree{k}_Wood", bark, (x, y, -7), yaw, s, shadow=False)
        put(f"Tree_{i}_Leaf", f"SM_Tree{k}_Leaf", leaf, (x, y, -7), yaw, s, shadow=False)
    for i in range(34):
        side = r.random()
        x, y = (r.uniform(-1800, 3300), r.uniform(-2835, -2805)) if side < 0.3 else ((r.uniform(-2300, -1830), r.uniform(-2700, 1200)) if side < 0.6
                                                                                else (r.uniform(3230, 3800), r.uniform(-2700, 1200)))
        put(f"Scrub_{i}", "SM_Shrub", leaf, (x, y, -7), r.uniform(0, 360), r.uniform(0.5, 1.3), shadow=False)
    put("Mesa", "SM_Mesa", surf("MI_Ext_Mesa", (0.10, 0.07, 0.055), 0.95), (0, 0, 0), 0, shadow=False)
    for k, c, n in (("Sodium", SODIUM, 700.0), ("White", (0.9, 0.95, 1.0), 600.0), ("Red", (1.0, 0.06, 0.03), 500.0), ("Green", (0.1, 1.0, 0.5), 400.0)):
        put("Town_" + k, "SM_Town_" + k, glow("MI_ExtGlow_Town" + k, c, n), (0, 0, 0), 0, glow=True)

    # traffic: each car's parts hang on its body, which ALFMotelAmbience drives
    paint_ = [surf(f"MI_Ext_CarPaint_{i}", c, 0.25, Wet=0.6, Variation=0.0) for i, c in enumerate(((0.03, 0.035, 0.045), (0.16, 0.15, 0.14), (0.12, 0.02, 0.02)))]
    head, tail = glow("MI_ExtGlow_Head", (1.0, 0.92, 0.78), 9000.0), glow("MI_ExtGlow_Tail", (1.0, 0.03, 0.015), 160.0)
    for i, (x, y, yaw) in enumerate(((-17000, -3640, 0), (18500, -3240, 180), (-17600, -3640, 0))):
        root = put(f"Traffic_{i}", "SM_FarCar_Body", paint_[i], (x, y, -3), yaw, shadow=False, tags=["Traffic"])
        root.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        kids = [put(f"Traffic_{i}{p}", f"SM_FarCar{p}", m, (x, y, -3), yaw, shadow=False, glow=g_)
                for p, m, g_ in (("_Glass", pane, False), ("_Wheels", G["RUBBER"], False), ("_Head", head, True), ("_Tail", tail, True))]
        d = 1 if yaw == 0 else -1
        kids.append(G["light"](unreal.SpotLight, f"Traffic_{i}_Beam", (x + d * 235, y, 62), rot(yaw=yaw, pitch=-3), lumens=2600.0, kelvin=4300.0,
                               radius=3500.0, shadows=False, outer_cone_angle=34.0, inner_cone_angle=8.0, source_radius=8.0,
                               volumetric_scattering_intensity=1.5))
        for k in kids:
            k.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            k.attach_to_actor(root, "", unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
    for i, (x, y, yaw, c) in enumerate(((2100, -4550, 95, 1), (2900, -4560, 86, 0), (-900, -4500, 5, 2), (5400, -4650, 88, 1), (6600, -4640, -92, 0))):
        for p, m in (("_Body", paint_[c]), ("_Glass", pane), ("_Wheels", G["RUBBER"])):
            put(f"FarParked_{i}{p}", f"SM_FarCar{p}", m, (x, y, -7), yaw, shadow=False)


def sky(ambient=8.0):
    """The cloud, lit by the town, as a dome; the sky light captures it, so the same glow is the lot's ambient."""
    a = G["actors"].spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(800, -600, 0), G["rot"]())
    a.set_actor_label("SkyGlow")
    a.set_actor_scale3d(unreal.Vector(1200, 1200, 1200))
    c = a.static_mesh_component
    c.set_static_mesh(G["asset"]("/Engine/BasicShapes/Sphere.Sphere"))
    c.set_material(0, MATS["sky"])
    c.set_cast_shadow(False)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    c.set_editor_property("affect_dynamic_indirect_lighting", False)
    c.set_editor_property("affect_distance_field_lighting", False)
    c.set_editor_property("visible_in_ray_tracing", False)
    s = G["actors"].spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
    s.set_actor_label("SkyLight")
    sc = s.get_component_by_class(unreal.SkyLightComponent)
    sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sc.set_editor_property("real_time_capture", True)
    sc.set_editor_property("lower_hemisphere_is_black", False)
    sc.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.02, 0.016, 0.012, 1.0))
    sc.set_intensity(ambient)


# ---------------------------------------------------------------------------------------------------------------
# Facade furniture (R0-32, R0-48, R0-49, R0-50), one call per room from the map's facade()
# ---------------------------------------------------------------------------------------------------------------
def facade_materials(door):
    mi = G["mi"]
    D = {}
    # Four doors that wear differently: the same paint at other scales and places, other tints.
    for i, (tile, t2, mix, tint, grime) in enumerate(((180, 220, 0.40, (0.36, 1.00, 0.94), 0.6), (131, 287, 0.75, (0.30, 0.86, 0.90), 0.9),
                                                      (247, 163, 0.20, (0.42, 1.05, 0.90), 0.5), (209, 119, 0.95, (0.32, 0.80, 0.78), 1.0))):
        D[i] = mi(door, f"MI_Ext_Door_{i}", {"TileCm": tile, "Tile2Cm": t2, "Mix": mix, "Grime": grime, "Streaks": 0.7, "Variation": 0.15}, {"Tint": tint})
    MATS["doors"] = D
    MATS["hardware"] = surf("MI_Ext_SheetMetal_Hardware", (0.34, 0.29, 0.21), 0.32, MetallicMul=1.0, Variation=0.2)
    MATS["kick"] = surf("MI_Ext_SheetMetal_Kick", (0.20, 0.195, 0.18), 0.5, Variation=0.25, Grime=1.0)
    MATS["alu"] = surf("MI_Ext_SheetMetal_WinFrame", (0.23, 0.22, 0.20), 0.45, Grime=0.5, Streaks=0.6, Wet=0.2)
    # Beige plastic gone yellow, at three ages.
    MATS["ac"] = [surf(f"MI_Ext_SheetMetal_AC_{i}", c, 0.55, Streaks=0.7, Grime=0.6, Variation=0.12)
                  for i, c in enumerate(((0.43, 0.38, 0.28), (0.36, 0.31, 0.21), (0.46, 0.42, 0.34)))]
    MATS["ac_dark"] = surf("MI_Ext_SheetMetal_ACDark", (0.035, 0.033, 0.03), 0.8)


def room_front(label, num, floor, origin, along, u0, z0, push):
    """Window frame and sill, AC unit, door hardware and their dirt. Returns nothing; the slab and glass stay the map's."""
    (ox, oy), (dx, dy) = origin, along
    nx, ny = dy, -dx
    yaw = math.degrees(math.atan2(dy, dx))
    at = lambda u, out, z: (ox + dx * (u0 + u) + nx * out, oy + dy * (u0 + u) + ny * out, z0 + z)
    g = random.Random(num * 7)
    put(f"{label}_{num}_WinFrame", "SM_Window_Frame", MATS["alu"], at(280, 0, 155), yaw)
    put(f"{label}_{num}_WinSill", "SM_Window_Sill", G["WALKWAY"], at(280, 0, 155), yaw)
    ac = MATS["ac"][num % 3]
    put(f"{label}_{num}_AC", "SM_AC_Case", ac, at(280, 0, 48), yaw, collide="complex")
    put(f"{label}_{num}_ACSlats", "SM_AC_Slats", ac, at(280, 0, 48), yaw, shadow=False)
    put(f"{label}_{num}_ACDark", "SM_AC_Dark", MATS["ac_dark"], at(280, 0, 48), yaw, shadow=False)
    tags = ["PushDoorPart"] if push else None
    hw = put(f"{label}_{num}_Hardware", "SM_Door_Hardware", MATS["hardware"], at(89, -6, 104), yaw, tags=tags)
    kick = put(f"{label}_{num}_Kick", "SM_Door_Kick", MATS["kick"], at(89, -6, 104), yaw, tags=tags, shadow=False)
    if push:
        for a in (hw, kick):
            a.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    into = yaw + 90      # a wall mark projects into the wall
    mark(f"AcRust_{num}", at(280 + g.uniform(-20, 20), 0, 12), RUST if num % 2 else RUST_THIN, 80, 34, g.choice((0.45, 0.6, 0.75)), into, False, depth=8)
    mark(f"AcWater_{num}", at(285, 0, 10), WATER, 100, 40, 0.4, into, False, depth=8)
    mark(f"SillRun_{num}", at(280 + g.uniform(-50, 50), 0, 62), WATER, 120, 60, g.choice((0.3, 0.45)), into, False, depth=8)
    mark(f"AcDrip_{num}", at(280 + g.uniform(-25, 25), 22, 0), SPILL, 46, 34, 0.35, g.uniform(0, 360), rough=0.2)
    if not push:         # 205's door swings: marks in the world would stay behind
        mark(f"DoorKick_{num}", at(89 + g.uniform(-8, 8), -3, 34), KICK, 84, 46, g.choice((0.35, 0.5, 0.6)), into, False, depth=6)
        mark(f"DoorHand_{num}", at(124, -3, 102), HAND, 26, 44, g.choice((0.3, 0.45)), into, False, depth=6)
        if g.random() < 0.6:
            mark(f"DoorDirt_{num}", at(89 + g.uniform(-25, 25), -3, g.uniform(60, 170)), DIRT, 60, 60, 0.3, into, False, depth=6)
    for k in range(2):
        mark(f"WallDirt_{num}_{k}", at(g.choice((18, 170, 378)), 0, g.uniform(40, 230)), g.choice((MOULD, DIRT, WATER)), g.uniform(40, 90),
             g.uniform(60, 130), g.choice((0.25, 0.4)), into, False, depth=6)


def dumpster(x, y, yaw):
    green = surf("MI_Ext_SheetMetal_Dumpster", (0.05, 0.10, 0.06), 0.55, Wet=0.6, Grime=1.0, Streaks=1.0, Variation=0.3, FloorEveryCm=1000)
    g = G["pick4k"]("MI_Motel4K_Dumpster", green)
    lid = surf("MI_Ext_DumpsterLidRubber", (0.028, 0.03, 0.032), 0.45, Wet=0.7, Variation=0.2)
    bag = surf("MI_Ext_BagRubber", (0.014, 0.014, 0.016), 0.28, Wet=0.6)
    card = surf("MI_Ext_Cardboard", (0.24, 0.16, 0.09), 0.85, Wet=0.8, Variation=0.25)
    for part, m, c in (("Body", g, "complex"), ("Lids", lid, "complex"), ("Wheels", G["RUBBER"], "none"), ("Bags", bag, "complex"), ("Card", card, "none")):
        put(f"Dumpster_{part}", f"SM_Dumpster_{part}", m, (x, y, 0), yaw, collide=c)
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    at = lambda a, b, z: (x + a * c - b * s, y + a * s + b * c, z)
    for i, (u, w, h) in enumerate(((-54, 34, 78), (18, 34, 60), (54, 34, 84))):
        mark(f"DumpRust_{i}", at(u, -75, 74), RUST, w, h, 0.8, yaw + 90, False, depth=9)
    mark("DumpPool", at(10, -120, 0), OIL, 260, 170, 0.6, yaw, rough=0.25)
    mark("DumpSpill", at(-110, -90, 0), SPILL, 120, 90, 0.5, yaw + 40, rough=0.3)
    put("DumpScraps", "SM_Scraps", card, at(-20, -110, 0), yaw + 15, 1.6, shadow=False)


# ---------------------------------------------------------------------------------------------------------------
# Wet, dirty cars with their own plates (R0-46, R0-47): children of City Sample's own instances, kept in our folder
# ---------------------------------------------------------------------------------------------------------------
CAR_LOOKS = ({"rgb": (0.020, 0.034, 0.075)}, {"rgb": (0.13, 0.012, 0.012)}, {"rgb": (0.33, 0.30, 0.235)}, {"rgb": (0.028, 0.052, 0.040)})


def car_material(m, chain, n):
    """The material a parked car's slot should wear; chain: its own name and its parents'."""
    mi = G["mi"]
    if "M_veh_licensePlate" in chain:
        x, y = (n % 2) * 0.5, (n // 2) * 0.5
        return mi(MATS["plate"], f"MI_ExtPlate_{n}", None, {"Cell": (x + 0.002, y + 0.002, x + 0.498, y + 0.498)})
    dirty = {"Dust Amt PI": 0.35, "Dust Opacity PI": 1.0, "DirtSplatter Mask High PI": 0.55, "Dirt Roughness PI": 0.35, "Dust Roughness PI": 0.45}
    grime = {"Dirt Color PI": (0.085, 0.07, 0.055, 0.55), "Dust Color PI": (0.11, 0.095, 0.08, 1.0), "DirtSplatter Color PI": (0.07, 0.055, 0.04, 0.7)}
    if "M_Veh_CarPaint" in chain:
        s = dict(dirty, **{"Min Roughness": 0.03, "Max Roughness": 0.16, "Orange Peel Size": 7.0, "Orange Peel Strength": 0.22})
        v = dict(grime, BaseColor=CAR_LOOKS[n % 4]["rgb"] + (0.0,))
        peel = EAL.load_asset("/Game/CitySampleVehicles/Texture/Surface/T_OrangePeel_N")
        vt = bool(peel and peel.get_editor_property("virtual_texture_streaming"))
        c = mi(m, f"MI_Ext_CarPaint_Car{n}", s, v, None if vt else {"Orange Peel Normal": props.texture("T_Ext_Beads_N", "normal")})
        for sw in ("Paint Variation", "Albedo Variation"):   # they look the colour up by a random number a parked copy lacks: all cars came out off-white (E2-05)
            unreal.MaterialEditingLibrary.set_material_instance_static_switch_parameter_value(c, sw, False)
        unreal.MaterialEditingLibrary.update_material_instance(c)
        return c
    if "M_Veh_Opaque" in chain and ("M_veh_plastic_gloss" in chain or "M_veh_plastic_matte" in chain):
        return mi(m, f"MI_Ext_Vehicle_Trim{n}_{m.get_name()[-12:]}", dirty, grime)
    return m


# ---------------------------------------------------------------------------------------------------------------
def tex4k(name):
    """{texture parameter: asset} of one of Jack's 4K sets, or {} on a clone without them."""
    out = {}
    for k, f in (("BaseColor", "D"), ("Normal", "N"), ("ORM", "ARM")):
        p = f"/Game/Textures4K/{name}/T_{name}_4K_{f}"
        if not EAL.does_asset_exist(p):
            return {}
        out[k] = EAL.load_asset(p)
    return out


def surface_from(parent, name, a, b, scalars, tint):
    A, B = tex4k(a), tex4k(b)
    if not A or not B:
        return parent
    tx = {k + "A": v for k, v in A.items()}
    tx.update({k + "B": v for k, v in B.items()})
    return G["mi"](parent, name, scalars, {"Tint": tint}, tx)


def stairs(n, rise, run, parent):
    """Worn precast treads (R0-55): a chipped, foot-worn nosing on each step over a solid flight."""
    con = surface_from(parent, "MI_Ext_StairConcrete", "BrushedConcrete2", "CrackedConcrete",
                       {"TileCm": 190, "Tile2Cm": 260, "Mix": 0.8, "Variation": 0.3, "Grime": 1.0, "Streaks": 0.4, "FloorEveryCm": 16.667,
                        "Wet": 0.55, "Puddle": 0.16, "PuddleScaleCm": 60, "Saturation": 0.6}, (0.62, 0.59, 0.54))
    g = random.Random(18)
    for i in range(n):
        x0, top = -400 + i * run, rise * (i + 1)
        put(f"Step_{i:02d}", f"SM_Step_{g.randrange(3)}", con, (x0, -90, top), 0, (1, 1 if g.random() < 0.5 else -1, 1), collide="box")
        G["span"](f"StepBody_{i:02d}", x0 + 2.6, -160, 0, 0 if i == n - 1 else x0 + run + 3, -20, top - 3, con, collide=False, bevel=0.0)
        if i % 3 == 1:
            mark(f"StepDirt_{i}", (x0 + 14, g.uniform(-130, -50), top), g.choice((SCUFF, DIRT, SPILL)), g.uniform(30, 60), 20, 0.3, g.uniform(-20, 20))


TUBE_COLORS = ((0.78, 1.0, 0.68), (0.86, 1.0, 0.80), (0.70, 1.0, 0.62), (1.0, 0.92, 0.74), (0.82, 1.0, 0.74))


def walkway_tube(n, x, y, z, yaw, tags, housing, ies):
    c = TUBE_COLORS[(n * 3) % 5]
    put(f"TubeHousing_{n}", "SM_TubeFixture", housing, (x, y, z + 2), yaw, shadow=False)
    put(f"Tube_{n}", "SM_Tube", G["mi"](MATS["tube"], f"MI_Ext_Tube_{(n * 3) % 5}", {"Bright": 450.0}, {"Color": c}), (x, y, z + 2), yaw, glow=True,
        tags=tags)
    p = dict(source_width=118.0, source_height=6.0, barn_door_angle=80.0)
    if ies:
        p["ies_texture"] = ies
    G["light"](unreal.RectLight, f"Fluo_{n}", (x, y, z - 9), G["rot"](pitch=-90, yaw=yaw), lumens=(560.0, 820.0, 430.0, 700.0)[n % 4], color=c,
               radius=900.0, tags=tags, **p)


def machine_fronts():
    """The soda and ice machines' printed, back-lit fronts (they were plain white panels)."""
    tex = props.texture("T_Ext_Signs")
    for k, loc, size, pitch, nits in (("soda", (1438.5, -215, 112), (158, 1.4, 79), 90, 5.0), ("ice", (1438.5, -115, 150), (62, 1.4, 34), 0, 5.0)):
        m = G["mi"](G["PANEL_MAT"], f"MI_ExtSign_{k}", {"Glow": nits, "Roughness": 0.25}, {"Cell": props.SIGN_CELLS[k]}, {"Atlas": tex})
        G["box"](f"Front_{k}", loc, size, m, r=G["rot"](yaw=-90, pitch=pitch), shadow=False, collide=False)
