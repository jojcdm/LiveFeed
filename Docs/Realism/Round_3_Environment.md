# Round 3: environment test

Judged from the stills of both tours in `Saved/Playtest/Realism_R3`. `R/` = `range_env/frames`, `M/` = `motel_env/frames`, `.png` left off.
All 14 overview sheets were read, then well over 100 enlarged crops, sets of consecutive frames, and 12 frames from the six real clips.
Scale: 100 = cannot be told from real footage, 90 = an expert needs time, 80 = best released AAA, 65 = good AAA, 50 = decent indie.
The chosen look (fisheye, crisp shutter, grain, cool grade, crushed blacks, overlay) is not marked down, only its execution.
Fixes are likely fixes, worked out from the picture. No asset, script or map was opened to prove a cause.

## Scores

| Area | Score | Why |
|---|---|---|
| Range architecture and surfaces | 55 | Convincing at first glance. The block wall, ceiling tile and baffles fail inside two metres. |
| Motel exterior | 49 | The lot view and the upper walkway are strong. The stair, the far side of the road and the end wall are not. |
| Room 205 | 53 | Good layout, colour and mood. Cloth, stains and the lamp give it away. |
| Bathroom | 54 | Porcelain now reads as porcelain. Towel, curtain and grout do not hold. |
| Props and dressing | 45 | Plenty of objects, most too clean, too simple or stamped out from one pattern. |
| Lighting | 49 | Wide lit views work. Near views drop to black around one hot spot, and light sources do not behave like light sources. |
| Weather | 51 | Rain is visible and stays outdoors. It hardly touches anything it lands on. |
| Vehicles | 46 | Right shapes and colours. Lamps, trim, plates and wet paint fail near the lens. |
| Image quality | 56 | Steady and free of heavy ghosting. Broken thin lights, grainy shadow edges, outlines, no true white. |
| **Environment** | **50** | See below. |

**How the one score was reached.** The plain average is 51. One point comes off because the faults sit where a player spends time: close to walls, on the stair, beside the cars and in the weapon beam. It is a decent indie environment with several AAA-looking wide shots, not a AAA environment.

**What already works, keep it:** M/01_lot_still_072 (wet lot and motel), M/52_walkway_002 (walkway), M/51_stairs_climb_060 (paint and graffiti on block), M/57_door205_002 (first look into the room), M/37_gas_station_005 (drop rings in the puddle), R/01_overview_back_003, R/34_far_look_back_003, R/29_floor_joint_003 (concrete floor).

## Measurements

Last frame of each step, overlay included. Black = grey below 16, clipped = grey above 250.

| | Median grey | Median black share | Steps over 40% black | Clipped |
|---|---|---|---|---|
| Range, 41 steps | 83 | 3% | 4 | under 0.1% in every step |
| Motel, 91 steps | 44 | 24% | 24 | under 0.1% in every step |
| Real clips, 12 frames | 26 to 97 | 0.3% to 49% | 1 | 0.2% to 4.2% |

Lamps, tubes and the centre of the weapon light stop at grey 245 to 250. Dark real frames do exist, so darkness alone is not the fault; how often it happens here and how little is left in it is.

## Findings, worst first

5 = breaks the illusion at once, 4 = plain to any viewer, 3 = seen when looking, 2 = small, 1 = nitpick.

| ID | Sev | Map and place | What is wrong | Evidence | What the real thing looks like | Likely fix |
|---|---|---|---|---|---|---|
| E3-01 | 5 | Motel, diner and fuel station | Blank boxes with black slots for windows and one or two pure white rectangles. The diner sign says open 24 hours over a dark, empty building. The fuel station shows no pumps. | M/39_diner_near_003, M/38_diner_005, M/37_gas_station_005 | Wide glass front, booths, counter, menu boards, light spilling on the ground. A pump island under a canopy. | Window material with fake room depth, real frames and blinds, lit interior cards, spill lights, pumps and kerb island. Or block the player from crossing the road and keep them far away. |
| E3-02 | 4 | Both maps, near views | The weapon light is a small hot pool, often at the bottom edge, with almost nothing round it. 24 of 91 motel steps are over 40% black. Walls, cars and props a metre away vanish. | M/07_car_wheel_003, M/33_dumpster_close_003, M/71_room_wallpaper_002, M/76_room_closet_003, R/40_dark_wall_003 | A wide dim spill round the hot spot, and light bouncing off walls into a small room. Real cameras lift the shadows into murky noise. | Add a wide spill cone at 5 to 10% strength, stronger bounce, let exposure rise about one stop in dark rooms, and raise the toe slightly with sensor noise in it. |
| E3-03 | 4 | Motel, road by the fuel station | The station's light on the road ends in a straight vertical and a straight horizontal edge, like a cut-out rectangle. It stays there in all frames of the step. | M/41_scrub_001 to 003 | Light fades smoothly with distance. | Looks like a light's reach or a box-shaped light limit cutting off. Raise the radius, soften the falloff, check rect light barn doors and any box light function. |
| E3-04 | 4 | Motel, outside stair | From the side the stair is one solid block with faint stacked bands, and one crack pattern runs across all of it. Treads have smooth melted dips instead of chips. | M/48_stair_side_002, M/49_stair_under_003, M/51_stairs_climb_090 | Precast treads on steel stringers with daylight between, or a poured flight with a sloped underside. Chips are sharp and show stone. | Rebuild as precast treads on stringers. Replace the bent nosings with sharp broken chips, a worn centre line and steel or grit nosing. |
| E3-05 | 4 | Motel, tall side wall by the stair | The painted block texture repeats in obvious columns, with a hard horizontal seam halfway up. | M/47_stair_003, M/44_side_wall_002 | Stains start at real causes: roof edge, pipes, cracks. No two areas match. | Plain block base with separate large stain and peel masks placed by hand, random offset per area, remove the seam or turn it into a real joint. |
| E3-06 | 4 | Range, all block walls | The pits are long worm-like grooves, as deep and dense on every block, and stand out as raised squiggles in raking light. This is the largest surface on the map. | R/26_wall_grazing_003, R/09_rear_right_003, R/23_wall_block_003 | Painted block has small round pinholes half filled with paint, with smooth and rough blocks mixed. | New height and normal from a block scan, strength down by half or more, 3 or 4 block variants, paint drips and roller marks. |
| E3-07 | 4 | Range, far end | The backstop cannot be seen. The last third of the hall is a black hole even with room lights on, and at the trap the frame is black above a pool of light. | R/31_far_lane_003, R/32_far_back_002, R/33_berm_003 | The target end is the brightest part of a range, with a lit rubber or steel trap full of hits. | Add target-line lights aimed at the trap behind the last baffle. Lighter, shot-up trap surface with lead dust and torn rubber. |
| E3-08 | 4 | Motel, lot lamp | From below, the pole ends in a thin point and the lamp burns in empty air beside it. No arm or housing can be seen. | M/30_lamphead_004, M/31_rain_lamp_036, M/42_sky_005 | A dark housing with a lens on a clear arm, lit by its own light. | Thicker arm and housing, put the glow at the lens and behind the housing, cut the haze in front of it. Remove the hot strip on the pole. |
| E3-09 | 4 | Motel, soda machine | The big print is low resolution. Letters have stair-stepped edges at one to two metres, and the front is one flat red sheet. | M/26_soda_002, M/27_soda_close_003 | Sharp backlit print behind scratched plastic, coin slot, bill reader, dented lower panel. | 4K label art or distance-field text, turn off streaming for it, add slots, reader, seams and an inner light. |
| E3-10 | 4 | Motel, dumpster | The same orange flame-shaped rust mark is stamped at least six times. The walls are otherwise clean green and the foot is a plain cube. | M/32_dumpster_002, M/33_dumpster_close_003 | Dents, scrapes to bare metal, rust at seams and base, grime runs, stickers, caster wheels. | Remove the decals. Use an edge and cavity mask for rust, dent the panels, add wheels and a company sticker. |
| E3-11 | 4 | Motel, navy car nose | Both headlamps are black shapes, the grille is a dark plate with a few loose lines, and the number plate hangs crooked below the bumper. | M/12_car_front_003, M/53_rail_003 | Clear lamp lenses with reflectors that flash back at the light. A plate in a holder, flat on the bumper. | Glass lens over a bright reflector bowl, full grille, seat the plate in a holder. Same for tail lamps with prism texture. |
| E3-12 | 4 | Room 205, bedside lamp | The lamp is on, yet its shade is opaque dark grey-green near the lens while a hot strip burns at the top. From across the room it is cream. | M/64_room_lamp_003, M/63_room_night_002, against M/81_room_lighton_002 | A lit cloth shade is the warmest, brightest thing in the room from every side, with a soft bulb hot spot. | Two-sided see-through or emissive shade with a bulb gradient, and let the lamp light it from inside. |
| E3-13 | 4 | Bathroom, floor towel | A flat square sheet with rope-like ridges and saw-tooth edges. It has no thickness. | M/90_bath_floor_003, M/82_bath_door_003 | A slumped heap with soft folds, terry loops and a wet, darker part. | Simulate a cloth of 5 mm or more, dense mesh, terry normal and fuzz. |
| E3-14 | 3 | Motel, rain on things | Streaks are seen in the air, but car paint and glass show no beads or runs, no drip line falls from the roof edges, and wide parts of the lot look dry. | M/10_car_glass_002, M/14_pickup_side_002, M/17_facade_005, M/01_lot_still_072 | Beads and runs on every panel, curtains of drips at gutters, splashes on hard ground, dark soaked asphalt. | Bead and run layer on cars and rails, drip emitters along roof edges, splash sprites, darker and smoother asphalt everywhere. |
| E3-15 | 3 | Motel, rain in the air | All streaks are thin, crisp needles of similar brightness. No large soft drops near the lens and none on it. | M/01_lot_still_060 to 062, M/01_lot_still_072 | A mix of faint mist and a few blurred near streaks, drops on the lens cover that smear the lamps. | Three depth layers, streak brightness by lamp distance, a light lens-drop layer outdoors. |
| E3-16 | 3 | Both maps, bright lights | Nothing reaches white, and lamps only get a round soft glow. | M/30_lamphead_004, M/24_ceil_fluo_003, R/12_fixture_close_002 | In the real clips street lamps burn out, throw long streaks across the cover and leave a faint ghost spot. | White point to 255, streak and ghost flare tied to bright lights, stronger through a smeared cover. |
| E3-17 | 3 | Motel, tubes seen from the lot | Walkway tubes break into jagged dashes, and the break pattern changes between frames. Rail bars break up too. | M/01_lot_still_080 to 082 | A clean, slightly blown bar. | Thicker stand-in tubes at distance, glow sized by distance, more history on thin parts or a higher inner resolution. |
| E3-18 | 3 | Both maps, shadow edges | Soft shadow edges turn to coarse pepper grain that does not match the sensor grain. | M/84_bath_sink_003, R/16_divider_foot_002, R/20_target_close_002 | A smooth fade with even grain over the whole frame. | More shadow rays or samples, smaller light source size, a stronger shadow filter before the grain pass. |
| E3-19 | 3 | Motel, asphalt and desert edge | Asphalt is one even speckle with single long cracks. The edge to the desert is a clean line, and the dirt has no mud, litter or wash. | M/35_road_003, M/46_far_east_003, M/02_lot_ground_002 | Patches, sealed cracks, oil under parking bays, broken edges with gravel washed over them. | Large patch and oil decals, crack sealant, a blended broken edge with loose gravel and wet mud. |
| E3-20 | 3 | Motel, trees and brush | Trees are round balls of specks on smooth trunks, all alike. Grass clumps stand alone like pot plants. | M/46_far_east_003, M/40_tree_002, M/35_road_003 | Uneven open crowns with bare twigs, broken limbs, brush in patches of mixed age. | Replace with scanned desert trees, 4 or more kinds, brush scatter by density with dead stems and litter. |
| E3-21 | 3 | Motel, cars, body and trim | Paint is coarsely pebbled in the beam, panel gaps are soft, the pickup's handles and tailgate latch are black lumps, and the mirror is plain grey. | M/08_car_plate_003, M/13_pickup_003, M/14_pickup_side_002, M/10_car_glass_002 | Fine flake under smooth clear coat, tight dark gaps, readable handles, rubber seals. | Shrink flake and orange peel by about 5 times, model gaps and handles, add seals, badges, dirt at sills. |
| E3-22 | 3 | Motel, car interior | Seats and dash are one clean beige with hard shadow blocks. No belts, stitching, screen or clutter. | M/11_car_interior_003 | Dark plastics, seams, belts, papers and cups, dusty tinted glass. | Split materials, add belts and clutter, dirt and tint on the glass. |
| E3-23 | 3 | Range, ceiling tile | Fissures are far too large and sharp, the pattern repeats tile by tile, and the brown stains share one blob shape. | R/11_ceiling_003, R/12_fixture_close_002 | Fine pinholes and hairline fissures, some sagging or newer tiles, stains with dark rims that stop at the tile edge. | Scale the pattern to about a third, random turn per tile, 5 stain shapes, a few swapped and sagging tiles. |
| E3-24 | 3 | Range, baffles | Corrugated squares turned at right angles form a checker of bright stripes and moire, with a ragged lower edge. | R/28_baffle_under_002, R/31_far_lane_003, R/27_baffle_003 | Plywood or rubber-faced steel, straight edges, bullet strikes, visible hangers and bolts. | Flat rubber or ply panels with straight edges, bolts and strike marks, far weaker ridges. |
| E3-25 | 3 | Range, booth dividers | Damage is thin straight white lines and white flecks laid on top. The tape patches are flat grey copies that show the studs as if printed. | R/15_divider_close_003, R/13_booth_003 | Black gouges with torn rubber, soot near the muzzle, tape that wrinkles and lifts. | Cut the white lines, use dark gouges with depth, powder haze by the opening, wrinkled tape mesh. |
| E3-26 | 3 | Range, notice board | Notices carry rows of black dashes for text. The same cleaning sheet is pinned twice. | R/07_clock_003 | Small real text, signatures, dates, curled corners, old pin holes. | Set real text on 6 to 8 different sheets, curl and layer them. |
| E3-27 | 3 | Range, boxes and bin | The box label is a dark brown smear with unreadable type. The bin paper is hard lumps that look like popcorn or stone, in a low-sided bucket. | R/04_boxes_002, R/06_bin_003 | Printed card with crushed corners and torn tape. Soft creased sheets and torn targets in a liner. | Fix the label's contrast and blend, dent the box, use thin folded-sheet meshes and a bin liner. |
| E3-28 | 3 | Range, brass bucket | Cases look like solid pointed slugs pressed into a smooth brown mound. | R/09_rear_right_003 | Hollow straight cases with dark mouths and rims, lying at all angles, dull and bright mixed. | One correct hollow case, 300 or more settled by physics, no mound showing. |
| E3-29 | 3 | Range, room corner | A thick pure black strip runs up the wall corner from floor to ceiling. | R/09_rear_right_003, R/08_door_side_002 | Blocks meet in an interlocked corner with a thin caulk line. | Close the gap or recolour the corner strip, use wall-coloured caulk. |
| E3-30 | 3 | Range, runner mats | Two brown strips lie like printed sheets. They have streaks, no pile and almost no edge. | R/10_floor_back_003 | Ribbed carpet with a rubber lip, curled corners, dirt worn into the walk line. | Real 8 mm mesh with lip and curl, rib normal, fibre fuzz at the edge. |
| E3-31 | 3 | Room 205, bed | Sheets ripple like sand, pillows have hard dents like clay, and the quilt hem is a zigzag with even grid lines. | M/61_room_pillow_003, M/81_room_lighton_002, M/60_room_bed_003, M/62_room_quilt_003 | Long soft creases that run from tension points, flat worn quilt with puckered stitches. | Cloth simulation for all three, weave at true scale, remove the wave from the normal, smooth hem. |
| E3-32 | 3 | Room 205, window curtain | Pleats are stiff equal folds with a saw-tooth hem, like folded card. | M/67_room_table_002, M/70_room_curtain_003 | Uneven hang, gathered at the top, soft hem with weight, glow from outside light. | Simulated drape, thicker hem, two-sided see-through cloth. |
| E3-33 | 3 | Room 205, wall damage | Damp marks are dark contour lines like a map, and torn paper is flat grey cut-outs. | M/80_room_dark_048, M/80_room_dark_000 | Soft yellow-brown tide marks, bubbled seams, curled paper with a shadow under it. | Soft layered stain masks, small curled strip meshes at seams, paste residue under them. |
| E3-34 | 3 | Room 205, table and snacks | Grease marks on the pizza box are even, pale see-through circles. Food boxes, cup and bag are clean white and unlit by detail. | M/69_room_ptac_003, M/67_room_table_002, M/74_room_carpet_003 | Dark translucent grease from inside, crushed lid, creases, sauce, crumbs round it. | Repaint with irregular darker grease, dent and crease the meshes, crumbs and drips on table and carpet. |
| E3-35 | 3 | Motel, door to 205 | Dents or holes have glowing yellow-green rims and look like infected spots. | M/58_door_push_018 | Chipped paint to primer or metal, thin rust edge, no glow. | Recolour the rims to primer grey and dark rust, make them smaller and sharper. |
| E3-36 | 3 | Bathroom, tile | Grout is wide, dark and equally dirty everywhere, and every tile has one tone. | M/83_bath_wide_003, M/84_bath_sink_003, M/89_bath_tile_002 | Narrow pale grout, darker low down and by the tub, small shifts in tone and level, a cracked tile. | Halve the grout width, dirt by height and corners, tone and tilt per tile, caulk at the tub. |
| E3-37 | 3 | Bathroom, shower curtain | Folds hang like equal stiff tubes, and light does not pass through. | M/87_bath_tub_003, M/88_bath_curtain_003 | Thin vinyl that clings and creases, bright when lit from behind, mildew at the hem. | Simulated drape, thin see-through material, mildew and water marks at the hem. |
| E3-38 | 3 | Bathroom, toilet | The bowl ends in a flat grey-black disc. | M/86_bath_toilet_003, M/89_bath_tile_002 | Clear water with a bright reflection and a visible throat, ring stain at the water line. | Model the trap, add a water surface, ring stain. |
| E3-39 | 3 | Motel, heater units | Exterior units are clean, pale boxes with sharp edges under heavily stained walls, the same on each bay. | M/21_ac_unit_003, M/54_deck_floor_003, M/17_facade_005 | Yellowed, dented grille, bent fins, rust at screws, a drip stain below. | Three worn variants, drip decals, bent fins, dirt on the top face. |
| E3-40 | 2 | Both maps, small bright things | Small light objects against dark wear a thin dark and light outline, like strong sharpening. | M/21_ac_unit_003 (cigarette ends), M/12_car_front_003 (far windows) | Camera sharpening exists but breaks up with compression. | Lower the sharpening by about a third and apply it before grain. |
| E3-41 | 2 | Motel, deck and walk floor | Square grey tiles with a random tone per tile read as an indoor floor kit. | M/54_deck_floor_003, M/23_walk_floor_003 | Broom-finished or painted concrete with joints every metre or more, worn walk line, rust by posts. | Poured concrete material, wear down the middle, drain and rust stains. |
| E3-42 | 2 | Motel, back lot | A pale half-disc with a straight left edge sits in the dark and cannot be identified. | M/45_back_lot_001 to 003 | Any object there would show a shape and a shadow. | Find it at the left edge of this view: likely a light patch cut by the wall or a prop without detail. |
| E3-43 | 2 | Room 205, picture | The frame has a blotchy brown and cream pattern like marble or leopard print. | M/72_room_picture_003, M/59_room_entry_002 | Cheap gilt or wood-look moulding with chipped corners. | Correct the frame material, chip the corners, dust on the glass. |
| E3-44 | 2 | Bathroom, ceiling | One foggy green surface with a flat vent. No paint texture, cracks or mould. | M/91_bath_ceiling_003 | Roller texture, peeling near the shower, dust on the vent blades. | Paint normal, peel and mould decals by the tub, dusty vent. |
| E3-45 | 2 | Range, target stands | Every base and post is the same clean, smooth brown with blurred patches. | R/22_target_stand_003, R/30_line_paint_003 | Raw lumber with grain, splinters, screws, stray hits and staples. | Lumber scan, three variants, hit holes and staples. |

Count: severity 5: 1. Severity 4: 12. Severity 3: 26. Severity 2: 6. Severity 1: 0. Total 45.

## Checked and found good

- **Frame to frame:** no double images or smearing seen in the stair climb, the dark turn or the walk into the room. Only the thin tubes (E3-17) were seen to shimmer.
- **Bathroom light:** it goes on and off in M/58_door_push and M/80_room_dark. This reads as a faulty tube and is not counted.
- **Print:** signs, plates and product labels all read the right way round.

## Limits of this test

- Step 16 (SUV) shows a wall and window, so the SUV was never judged up close. Move that camera.
- Step 85 was filmed while the bathroom light was off, so the mirror was not judged. Film it again with the light on.
- Step 14 (pickup) and most car steps are lit only low down. Car roofs and glass need a brighter pass.
- The video clips were not played. Shimmer and ghosting were judged from neighbouring stills only.

## The three changes that would raise the score most

1. **Make light behave (E3-02, 03, 07, 08, 12, 16, 18).** Spill and bounce for the weapon light, a lit target end, lamps that reach white and flare, no cut-off edges. It touches nearly every frame.
2. **Replace the large surfaces and the stair (E3-04, 05, 06, 23, 24).** Range block, ceiling tile, baffles, the motel end wall and the outside stair fill most of the view whenever the player is near them.
3. **Real cloth, worn props and wet cars (E3-10, 11, 13, 14, 21, 31, 32, 37).** Simulated fabric, unique damage, proper lamps and beads of rain on paint.

The buildings across the road (E3-01) are the cheapest severity 5 to remove: fix them or keep the player away.
