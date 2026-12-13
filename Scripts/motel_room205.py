# LIVE FEED - room 205 and its bathroom: walls behind the finishes, furniture, fixtures, litter and lights.
# Called by Scripts/create_motel_map.py with its helpers:  motel_room205.build(globals())
# Meshes and materials: /Game/LiveFeed/Motel/Room205 (Scripts/lf_room205_textures.py and lf_props_interior.py outside
# Unreal, then Scripts/import_room205.py). Positions are in the room's frame: origin = world (1620, -390, 300),
# x to the back wall (760), y to the north wall (380). Things against a wall face +Y at yaw 0:
# south wall yaw 0, north wall 180, window wall -90, partition and back wall 90.
import unreal

ORIGIN = (1620.0, -390.0, 300.0)
ROOT = "/Game/LiveFeed/Motel/Room205"
EAL = unreal.EditorAssetLibrary
SOFT, WOODEN, PLASTER, CERAMIC = "LF_Mat_Paper", "LF_Mat_Wood", "LF_Mat_Drywall", "LF_Mat_Concrete"

# (mesh, x, y, z, yaw, pitch, roll, options). Options: tag, walk (feet may pass: litter and cloth), noshadow, scale.
THINGS = [
    # The room's skin, curtains and bed are modelled in place.
    *[(f"Room_{n}", 0, 0, 0, 0, 0, 0, o) for n, o in (
        ("Walls", dict(walk=1)), ("Trim", dict(walk=1)), ("Ceiling", dict(tag=PLASTER)), ("Carpet", {}), ("BathFloor", {}), ("PeelFlaps", {}), ("Curtains", {}),
        ("BedFrame", dict(tag=WOODEN)), ("Bedspread", dict(tag=SOFT, walk=1)), ("TopSheet", dict(tag=SOFT, walk=1)), ("Closet", {}), ("Cables", {}))],
    ("PillowA", 324, 347, 56.5, 176, 0, -7, dict(tag=SOFT, walk=1)), ("PillowB", 252, 338, 56.5, 162, 0, 3, dict(tag=SOFT, walk=1)),
    # Bathroom.
    ("Sink", 520, 3.2, 0, 0, 0, 0, dict(tag=CERAMIC)), ("Toilet", 632, 3.4, 1, 0, 0, 0, dict(tag=CERAMIC)), ("Tub", 684, 3.0, 1, 0, 0, 0, dict(tag=CERAMIC)),
    ("MirrorCabinet", 520, 2.8, 151, 0, 0, 0, dict(extra="Mirror")), ("BathLight", 520, 2.8, 193, 0, 0, 0, dict(noshadow=1)),
    ("ShowerCurtain", 680.5, 3.0, 1, 0, 0, 0, {}), ("BathDoor", 487.5, 172, 1.5, 7, 0, 0, dict(tag=WOODEN)),
    ("ToiletPaper", 580, 3.2, 68, 0, 0, 0, {}), ("TowelBar", 622, 214, 126, 180, 0, 0, {}), ("BathBin", 572, 22, 1, 20, 0, 0, dict(walk=1)),
    ("Plunger", 669, 16, 1, 0, 0, 0, dict(walk=1)), ("Soap", 502.5, 10.5, 80.2, 12, 0, 0, {}), ("Vent", 592, 120, 276, 0, 0, 0, {}),
    ("FloorTowel", 640, 128, 0.8, 24, 0, 0, dict(walk=1)), ("Outlet", 560, 3.2, 112, 0, 0, 0, {}), ("Switch", 484 + 2.2, 80 - 12, 118, -90, 0, 0, {}),
    # Furniture.
    ("Dresser", 340, 6.5, 0.8, 0, 0, 0, dict(tag=WOODEN)), ("CrtTv", 315, 5, 77.8, 2, 0, 0, dict(tag="LF_Mat_Glass")), ("Duffel", 388, 29, 77.8, 6, 0, 0, dict(tag=SOFT)),
    ("Nightstand", 402, 374, 0.8, 180, 0, 0, dict(tag=WOODEN)), ("LampBase", 405, 353, 57.8, 20, 0, 0, dict(noshadow=1, tag="LF_Mat_SheetMetal")),
    ("LampShade", 405, 353, 97.8, 20, 3, 4, dict(noshadow=1)), ("Bulb", 405, 353, 99.8, 0, 0, 0, dict(noshadow=1)),
    ("Table", 66, 62, 0.8, 18, 0, 0, dict(tag=WOODEN)), ("Chair", 208, 44, 23.5, 10, 90, 0, dict(tag="LF_Mat_SheetMetal")),
    ("Ptac", 2.8, 110, 14, -90, 0, 0, dict(tag="LF_Mat_SheetMetal")), ("MiniFridge", 752, 262, 0.8, 90, 0, 0, dict(tag="LF_Mat_SheetMetal")),
    ("Microwave", 750, 262, 82.8, 92, 0, 0, dict(tag="LF_Mat_SheetMetal")),
    # On the furniture.
    ("Phone", 386, 345, 57.8, 196, 0, 0, {}), ("ClockRadio", 418, 341, 57.8, 168, 0, 0, {}), ("Ashtray", 52, 50, 75.6, 0, 0, 0, {}), ("PizzaBox", 74, 76, 75.6, 32, 0, 0, dict(tag=SOFT)),
    ("BeerBottle", 88, 46, 75.6, 140, 0, 0, {}), ("CanB", 60, 88, 75.6, 80, 0, 0, {}), ("Whiskey", 355, 34, 77.8, -12, 0, 0, {}), ("SodaCup", 362, 20, 77.8, 40, 0, 0, {}),
    ("CanA", 272, 38, 77.8, 60, 0, 0, {}), ("CigPack", 46, 62, 75.6, 25, 0, 0, {}), ("Remote", 278, 22, 77.8, 64, 0, 0, {}), ("Clamshell", 268, 20, 77.8, 190, 0, 0, dict(scale=0.9)),
    # On the walls and ceiling.
    ("Picture", 292, 377.2, 164, 180, 3.5, 0, dict(tag=SOFT)), ("NoSmoking", 2.8, 234, 158, -90, 0, 0, {}), ("Switch", 2.8, 234, 118, -90, 0, 0, {}),
    ("Thermostat", 474.4, 196, 150, 90, 0, 0, {}), ("SmokeDetector", 252, 226, 275.6, 0, 0, 0, {}), ("Outlet", 396, 376.5, 28, 180, 0, 0, {}),
    ("Outlet", 430, 3.4, 27, 0, 0, 0, {}), ("Outlet", 190, 3.4, 22, 0, 0, 0, {}), ("Outlet", 756.5, 268, 27, 90, 0, 0, {}),
    # Litter: off the line from the door (0, 300) past the bed's foot (260, 115) to the bathroom doorway (475, 130).
    *[(n, x, y, 1.3 + dz, yaw, p, r, dict(walk=1, tag=SOFT)) for n, x, y, dz, yaw, p, r in (
        ("Clamshell", 168, 128, 0, 205, 0, 0), ("PaperBag", 144, 150, 0, 60, 0, 0), ("SodaCup", 178, 152, 4.6, 130, 84, 0), ("Napkin", 188, 108, 0, 40, 0, 0), ("PaperBallA", 152, 108, 0, 0, 0, 0),
        ("PaperBallB", 196, 190, 0, 70, 0, 0), ("CanCrushed", 160, 172, 3.2, 20, 90, 0), ("BeerBottle", 176, 222, 3.1, 65, 90, 0), ("BeerBottle", 112, 102, 3.1, -30, 90, 0), ("CanA", 238, 88, 3.3, 112, 90, 0),
        ("FlyerA", 120, 214, 0, 24, 0, 0), ("Newspaper", 128, 330, 0, -14, 0, 0), ("WaterBottle", 92, 354, 3.2, 8, 90, 0), ("PaperBallA", 436, 62, 0, 120, 0, 0), ("CigPack", 372, 130, 0, 70, 0, 0),
        ("CrumpledShirt", 152, 288, 0, 35, 0, 0), ("CrumpledJeans", 412, 286, 0, 78, 0, 0), ("Napkin", 452, 250, 0, 10, 0, 0), ("FlyerA", 560, 320, 0, 130, 0, 0), ("CanCrushed", 520, 262, 3.2, 70, 90, 0),
        ("PaperBallB", 600, 356, 0, 10, 0, 0), ("PaperBallA", 594, 34, 0, 33, 0, 0), ("Napkin", 536, 62, 0, 72, 0, 0))],
    ("TrashBag", 696, 340, 0.8, 0, 0, 0, dict(walk=1, tag=SOFT)), ("TrashBag", 640, 352, 0.8, 140, 0, 0, dict(walk=1, tag=SOFT, scale=0.8)),
]


def build(g):
    box, rot, actors, light, mi = g["box"], g["rot"], g["actors"], g["light"], g["mi"]
    ox, oy, oz = ORIGIN
    back = g["WALL_INT"]

    def wall(label, x0, y0, z0, x1, y1, z1, tag):
        """A solid piece behind the finishes: what bullets and feet meet. Neighbours stay 0.2 cm apart, because a round
        that comes out of one body already touching the next starts inside that one, and the ballistics then skip it."""
        return g["span"](f"R205_{label}", ox + x0, oy + y0, oz + z0, ox + x1, oy + y1, oz + z1, back, shadow=False, bevel=0.0, tags=[tag])

    top = 280.0
    # Drywall and panelling in front of the block walls.
    for label, a in (("N", (0, 377.6, 760, 378.9)), ("S", (0, 1.1, 475, 2.4)), ("E", (757.6, 225, 758.9, 377)), ("BathS", (485, 1.1, 760, 2.4)), ("BathE", (757.6, 3, 758.9, 155))):
        wall(f"Drywall_{label}", a[0], a[1], 0, a[2], a[3], top, PLASTER)
    for label, a in (("N", (0, 376.85, 757, 377.35)), ("S", (3.5, 2.65, 474, 3.15)), ("E", (756.9, 225, 757.4, 376.6))):
        wall(f"Boards_{label}", a[0], a[1], 0, a[2], a[3], 97, WOODEN)
    wall("Tiles_S", 486, 2.6, 0, 684, 3.1, 130, CERAMIC)
    wall("Tiles_TubS", 684, 2.6, 0, 756, 3.1, 205, CERAMIC)
    wall("Tiles_TubE", 756.9, 3.4, 0, 757.4, 154, 205, CERAMIC)
    # The partition with its doorway, the wall behind the bathroom and the tub's chase: studs and drywall.
    wall("Partition_1", 475, 0, 0, 485, 90, top, PLASTER)
    wall("Partition_2", 475, 170, 0, 485, 225, top, PLASTER)
    wall("Partition_3", 475, 90, 205, 485, 170, top, PLASTER)
    wall("Partition_Y", 485.2, 215, 0, 760, 225, top, PLASTER)
    wall("Chase", 684, 155, 0, 757, 214.8, top, PLASTER)
    # Floors (the visible carpet and vinyl lie just above) and the deck over the lay-in ceiling.
    wall("Carpet", 0, 0, 0, 475, 380, 0.7, WOODEN)
    wall("CarpetBack", 475, 225, 0, 760, 380, 0.7, WOODEN)
    wall("BathSubfloor", 475, 0, 0, 760, 225, 0.8, WOODEN)

    count = 0
    for name, x, y, z, yaw, pitch, roll, o in THINGS:
        path = f"{ROOT}/Mesh/SM_R205_{name}"
        if not EAL.does_asset_exist(path):
            unreal.log_warning(f"LIVE FEED R205: no {path} (run Scripts/import_room205.py)")
            continue
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(ox + x, oy + y, oz + z), rot(yaw=yaw, pitch=pitch, roll=roll))
        count += 1
        a.set_actor_label(f"R205_{name}_{count}")
        c = a.static_mesh_component
        c.set_static_mesh(EAL.load_asset(path))
        s = o.get("scale", 1.0)
        a.set_actor_scale3d(unreal.Vector(s, s, s))
        tags = [o[k] for k in ("tag", "extra") if k in o]
        if tags:
            a.tags = [unreal.Name(t) for t in tags]
        if o.get("noshadow"):
            c.set_cast_shadow(False)
        if o.get("walk"):
            c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN, unreal.CollisionResponseType.ECR_IGNORE)

    # On the inside of the entrance door (they swing with it: ALFMotelAmbience, PushDoorPart).
    for name, y, z in (("DoorCloser", -62, 200), ("Notice", -89, 152)):
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(1608.5, y, oz + z), rot(yaw=-90))
        a.set_actor_label(f"R205_{name}")
        c = a.static_mesh_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_static_mesh(EAL.load_asset(f"{ROOT}/Mesh/SM_R205_{name}"))
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.tags = [unreal.Name("PushDoorPart")]

    # Lights: only what can be seen. The lamp is a bulb in a shade: soft light through the cloth, a pool down on the
    # nightstand, a scallop up the wall.
    lx, ly, lz = ox + 405, oy + 353, oz + 106
    warm = dict(kelvin=2500.0, contact_shadow_length=0.03)
    light(unreal.PointLight, "R205_Lamp", (lx, ly, lz), lumens=420.0, radius=800.0, source_radius=9.0, **warm)
    light(unreal.SpotLight, "R205_LampUp", (lx, ly, lz), rot(pitch=90), lumens=260.0, radius=500.0, source_radius=3.0, outer_cone_angle=42.0, inner_cone_angle=24.0, **warm)
    light(unreal.SpotLight, "R205_LampDown", (lx, ly, lz), rot(pitch=-90), lumens=260.0, radius=500.0, source_radius=3.0, outer_cone_angle=60.0, inner_cone_angle=36.0, **warm)
    light(unreal.RectLight, "R205_CRT", (ox + 311, oy + 57, oz + 102), rot(yaw=92), lumens=150.0, color=(0.72, 0.84, 1.0), radius=650.0, source_width=42.0, source_height=32.0, tags=["CRT"])
    # The bathroom's failing tube over the mirror.
    tube = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(ox + 520, oy + 11.2, oz + 193), rot())
    tube.set_actor_label("Bath_Tube")
    tc = tube.static_mesh_component
    tc.set_static_mesh(EAL.load_asset(f"{ROOT}/Mesh/SM_R205_BathTubeMesh"))
    tc.set_cast_shadow(False)
    tc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    tube.tags = [unreal.Name("Fail"), unreal.Name("G900")]
    light(unreal.RectLight, "Bath_Fluo", (ox + 520, oy + 14, oz + 192), rot(yaw=90, pitch=-18), lumens=1100.0, kelvin=3800.0, color=g["FLUO"], radius=700.0,
          source_width=58.0, source_height=4.0, barn_door_angle=88.0, tags=["Fail", "G900"])
    unreal.log(f"LIVE FEED R205: placed {count} meshes")
