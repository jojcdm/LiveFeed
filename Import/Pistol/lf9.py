"""LF-9 duty pistol: original, unbranded full-size 9 mm striker pistol for LIVE FEED.
Model frame (mm): X forward (bore axis), Y = gun's LEFT, Z up. Origin at the grip web.
"""
import json, math
from pathlib import Path
from build123d import *

OUT = Path(r'C:\Dev\LiveFeed\Import\Pistol\build'); OUT.mkdir(parents=True, exist_ok=True)
GRIP_DEG = 19.4
SLIDE_X = (-6.0, 180.0)
SLIDE_W, SLIDE_Z = 25.5, (-1.0, 27.0)
BORE_Z = 15.0
BARREL_X = (65.0, 179.0)
FRAME_X = (-22.0, 160.0)
WEB = Vector(-5.0, 0.0, -12.0)

def box(x0, x1, y0, y1, z0, z1):
    return Pos((x0+x1)/2, (y0+y1)/2, (z0+z1)/2) * Box(x1-x0, y1-y0, z1-z0)

def xz_prism(pts, half_w):
    face = Plane.XZ * Polygon(*pts, align=None)
    return extrude(face, amount=half_w, both=True)

def cyl_x(r, x0, x1, z=BORE_Z, y=0.0):
    return Pos((x0+x1)/2, y, z) * Rot(0, 90, 0) * Cylinder(r, x1-x0)

def slide():
    hw = SLIDE_W/2
    prof = Plane.YZ.offset(SLIDE_X[0]) * Polygon((-hw, SLIDE_Z[0]), (hw, SLIDE_Z[0]), (hw, 20), (hw-3.2, SLIDE_Z[1]),
                                                 (-hw+3.2, SLIDE_Z[1]), (-hw, 20), align=None)
    p = extrude(prof, amount=SLIDE_X[1]-SLIDE_X[0])
    p -= xz_prism([(170, -2), (182, -2), (182, 6)], 15)
    p -= box(54, 172, -9, 9, -2, 23)
    p -= box(-2, 55, -5, 5, 5, 21)
    p -= cyl_x(7.0, 170, 182)
    p -= box(56, 88, -14, 2, 17, 30)
    p -= box(-7, -5.4, -7, 7, 3, 20)
    for x0 in [i*3.0 for i in range(-1, 8)] + [140+i*3.0 for i in range(9)]:
        p -= box(x0, x0+1.4, hw-0.9, hw+1, 2, 19)
        p -= box(x0, x0+1.4, -hw-1, -hw+0.9, 2, 19)
    p += box(0, 10, -6, 6, SLIDE_Z[1]-0.5, 32.0)
    p -= box(-1, 11, -1.8, 1.8, 29.0, 33)
    p += box(166, 174, -1.7, 1.7, SLIDE_Z[1]-0.5, 32.0)
    p += box(60, 72, -hw-0.7, -hw+0.2, 15, 19)
    for s_ in (1, -1):
        p -= Pos(181, s_*(hw+2.2), 13) * Rot(0, 0, s_*14) * Box(30, 6, 40)
    p -= Pos(171, 0, 3.5) * Box(30, 40, 3.5) - Pos(171, 0, 3.5) * Box(30, 18, 4)
    p -= Pos(166.0, 0, 30) * Rot(0, 90, 0) * Cylinder(0.9, 1.0)   # dot in the post's rear face (towards the eye)
    p -= Pos(5, 0, 29.2) * Rot(0, 90, 0) * Cylinder(1.8, 12)
    return p

def barrel():
    p = cyl_x(6.5, BARREL_X[0], BARREL_X[1])
    p += box(56, 88, -8, 8, 8, 22)
    p += box(60, 75, -5, 5, 3, 8.5)
    p -= cyl_x(4.5, 50, 182)
    p -= cyl_x(5.0, 54, 70)
    p -= Pos(BARREL_X[1], 0, BORE_Z) * Rot(0, 90, 0) * Cone(4.5, 6.0, 1.6)
    return p

def frame():
    p = box(FRAME_X[0], FRAME_X[1], -11, 11, -16, -1)
    grip = xz_prism([(-7, -10), (45, -10), (41, -18), (10, -102), (-36, -102), (-5, -16)], 15)
    try:
        grip = fillet(grip.edges().filter_by(Axis.Y, reverse=True), radius=4.0)
    except Exception as e:
        print('grip fillet skipped:', e)
    p += grip
    p += xz_prism([(38, -14), (80, -14), (82, -22), (76, -46), (66, -50), (31, -50), (31, -40)], 6)
    p -= xz_prism([(44, -18.5), (72, -18.5), (73, -24), (68, -42), (62, -44.5), (37, -44.5), (42, -20)], 9)
    p -= box(46, 57, -4, 4, -21, -8)
    p += box(104, 152, -10.5, 10.5, -21, -16)
    for x in (110, 120, 130, 140):
        p -= box(x, x+3, -12, 12, -22, -18.5)
    p -= Pos(2.5, 0, -59) * Rot(0, GRIP_DEG, 0) * Box(30, 22, 100)
    p -= Pos(18.7, 0, -14) * Rot(0, GRIP_DEG, 0) * (Pos(0, 0, -99) * Box(90, 40, 24))
    p += box(34, 50, 11, 12.6, -6, -2)
    p += box(44, 50, 11, 12.6, -9, -2)
    p += box(54, 60, 11, 12.2, -13, -5)
    p += box(54, 60, -12.2, -11, -13, -5)
    p += box(30, 37, 14.5, 16.4, -27, -20)
    for s_ in (1, -1):
        p -= Pos(18, s_*24.5, -10) * Sphere(11)
    p -= Pos(162, 0, -18) * Rot(0, 35, 0) * Box(10, 30, 12)
    p -= Pos(-27, 0, -12) * Rot(0, 30, 0) * Box(10, 30, 10)
    return p

def trigger():
    blade = xz_prism([(47.5, -11), (52, -11), (54.5, -28), (52.5, -38.5), (48.5, -40), (47.2, -36), (49.5, -28)], 3.5)
    tab = xz_prism([(53.5, -24), (55.6, -26.5), (55.0, -31), (53.5, -32)], 0.8)
    return blade + tab

def magazine():
    p = Pos(0, 0, -43.5) * Box(27, 20, 87)
    p += Pos(0, 0, -90) * Box(33, 25, 6)
    p -= Pos(1, 0, -1) * Box(12, 9, 3)
    for i in range(6):
        p -= Pos(-13.5, 0, -12 - i*12) * Rot(0, 90, 0) * Cylinder(1.6, 3)
    p += Pos(15.5, 0, -90.5) * Box(3, 22, 5)
    return Pos(18.7, 0, -14) * Rot(0, GRIP_DEG, 0) * p

parts = dict(frame=frame(), slide=slide(), barrel=barrel(), trigger=trigger(), magazine=magazine())
shift = Pos(-WEB.X, -WEB.Y, -WEB.Z)
for n in parts:
    parts[n] = shift * parts[n]
    export_step(parts[n], str(OUT / f'lf9_{n}.step'))
    export_stl(parts[n], str(OUT / f'lf9_{n}_mm.stl'), tolerance=0.02, angular_tolerance=0.2)

def A(x, y, z):
    return [round(x - WEB.X, 2), round(y - WEB.Y, 2), round(z - WEB.Z, 2)]
anchors = {
    'frame_note': 'model frame mm: +X forward along bore, +Y = gun LEFT, +Z up; origin = grip web',
    'GripWeb': A(-5, 0, -12),
    'Muzzle': A(BARREL_X[1], 0, BORE_Z), 'Muzzle_dir': [1, 0, 0],
    'ShellEject': A(72, -12.75, 21), 'ShellEject_dir': [-0.15, -0.9, 0.4],
    'RearSightNotch': A(5, 0, 32), 'FrontSightTop': A(170, 0, 32),
    'SightLine_mm': 165.0,
    'SlideTravel_mm': 30.0, 'SlideTravel_dir': [-1, 0, 0],
    'TriggerTravel_mm': 5.0, 'TriggerTravel_dir': [-1, 0, 0],
    'TriggerFace': A(54.5, 0, -28),
    'MagazineDrop_dir': [-math.sin(math.radians(GRIP_DEG)), 0, -math.cos(math.radians(GRIP_DEG))],
    'SupportHandPalm_left': A(0, 15, -45), 'StrongHandPalm_right': A(0, -15, -45),
    'BoreAxis_z_above_web': BORE_Z - WEB.Z,
}
json.dump(anchors, open(OUT / 'lf9_anchors.json', 'w'), indent=1)
print('ok')

import trimesh
for n, slot in dict(frame='Frame', slide='Slide', barrel='Barrel', trigger='Trigger', magazine='Magazine').items():
    m = trimesh.load(OUT / f'lf9_{n}_mm.stl'); m.apply_scale(0.1)
    m.export(OUT.parent / f'SM_LF9_{slot}.obj')
print('obj ok')
