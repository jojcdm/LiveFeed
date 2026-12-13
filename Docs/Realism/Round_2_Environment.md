# Round 2: environment test

Judged from the stills of both tours in `Saved/Playtest/Realism_R2`. `R/` = `range_env/frames`, `M/` = `motel_env/frames`, `.png` left off.
Bar: 100 = real bodycam footage with the best current asset quality up close, 80 = top AAA release, 50 = decent indie game.
The decided look (fisheye, crushed blacks, grain, cool grade) is not marked down, only its execution.
A cause marked **(guess)** was not proved. Causes without that mark were read in the script or source file named. No asset was opened in the editor.

## Scores

| Area | Score | Why |
|---|---|---|
| Lighting and exposure | 46 | Wide shots hold up, but no frame has a clipped pixel, 17 of 132 frames are over 40% black, and the weapon light is a small hard disc. |
| Materials and textures | 28 | A grey stone-slab texture sits on curtains, porcelain, sheets, towels and plastics: the worst single fault in the build. |
| Geometry and modelling | 30 | Boxes, lathes and 7-sided cylinders. Most things fall apart inside two metres. |
| Set dressing and believability | 36 | Plenty of objects and good ideas, spoiled by backwards print, upside-down print, dashes for text and copied damage. |
| Exterior and weather | 33 | The first wide view works. The rest is snow-coloured desert, box buildings, lollipop trees and almost no visible rain. |
| Range | 41 | The best area at a glance. Bin, brass, cartons, baffles and berm fail close up. |
| Room 205 and bathroom | 31 | Good layout and colour, but it rains indoors and most soft or ceramic things look like rock. |
| Cars | 22 | Four off-white cars with shattered trim and dead lamps. Worse than the lot they stand in. |
| **Overall environment** | **34** | Believable for one second from far away, a game as soon as anything is near the lens. |

**What already works:** M/01_lot_still_072, M/52_walkway_002, M/58_door_push_090, R/01_overview_back_003 and R/19_downrange_003 read plausibly at a glance. Keep their layout and mood.

## Measurements

Last frame of every step, text overlay included. "Black" is grey below 16, "clipped" is grey above 250.

| | Median grey | Median black share | Frames over 40% black | Clipped |
|---|---|---|---|---|
| Range (41 frames) | 73 | 3.2% | 4 | 0.0% in all |
| Motel (91 frames) | 37 | 13.8% | 13 | 0.0% in all |
| Real clips (`real_stats.txt`) | lit 67-85, dark 24-43 | | | 0.10-2.28% |

Average exposure is therefore right. The faults are the missing highlights and the nearly black frames.

## Findings, worst first

Severity 5 = instantly says "game", 4 = obvious on a normal look, 3 = seen when near, 2 = seen when inspected.

| ID | Sev | Where | What is wrong | What reality or a AAA game shows | Fix |
|---|---|---|---|---|---|
| E2-01 | 5 | M/70_room_curtain_003, M/67_room_table_002 | Room curtains carry slab joints and cracks. They look like corrugated concrete panels. | Woven cloth with soft light through it, no joints. | `WHITE = "/Engine/EngineMaterials/DefaultDiffuse"` in `Scripts/import_room205.py:15` is the default `Tex` of every `flat()` and `fabric()` material. It is very likely a grey slab texture, not white (asset not opened, but the joints on screen match). Use `/Engine/EngineResources/WhiteSquareTexture`, then recheck all tints. The same path is in `create_motel_assets.py:285`, `create_scanned_surfaces.py:150,601` and `handoff_r5_r9/exterior_r8.py:242`. |
| E2-02 | 5 | M/86_bath_toilet_003, M/82_bath_door_003, M/84_bath_sink_003 | Toilet, seat, sink and tub are beige stone with joint lines. The sink has cracks fanning from the drain. | Glazed white porcelain: tight highlights, limescale, a rust trail. | As E2-01 (`Porcelain`), then roughness 0.05-0.1, clear coat and a separate limescale mask. |
| E2-03 | 5 | M/69_room_ptac_003, M/70_room_curtain_003, M/76_room_closet_003, M/83_bath_wide_003, M/91_bath_ceiling_003 | Rain streaks fall inside the closed room and the bathroom. | Dry air. | `LFMotelAmbience.cpp` `BuildRain` takes shelter boxes from actors tagged `RainShelter`. Wing B's roof covers the room but does not stop the rain. Likely a missing tag or shader slot for `B_Roof` **(guess)**. Also hide the rain whenever the camera is indoors. |
| E2-04 | 5 | M/67_room_table_002 (pizza box), M/66_room_dresser_003 (whiskey), M/62_room_quilt_003 (newspaper), M/65_room_tv_003 (can), M/63_room_night_002 (clock) | Product print is mirror-reversed. The clock's "12:00" reads "00:51". | Readable print. | The source art is right. The label UVs in `Scripts/lf_room205_smalls.py` (`cell()`, the quads at 98, 114, 127, 194, 243, 270, 344, 350, 475, `_sheet` at 318, the lathe labels at 150) run the wrong way for a left-handed world. Flip U there. Leave the NO SMOKING poster alone, it is right. |
| E2-05 | 5 | M/01_lot_still_072, M/13_pickup_003, M/25_post_003, M/55_deck_out_003 | All the cars are the same off-white, though the script asks for navy, red, beige and green. | Mixed colours and ages. | `CAR_LOOKS` (`motel_exterior.py`, about line 518) sets `BaseColor`, with no effect on screen. Colour probably comes from another parameter or from primitive data **(guess)**. Print the parent material's parameters and set the right one. |
| E2-06 | 5 | M/13_pickup_003, M/14_pickup_side_002, M/12_car_front_003 | Car detail is broken shards: tailgate badge and handle, mirror, grille slats, door handles as black rectangles. | Complete trim, panel gaps and badges at 1 m. | `create_motel_map.py:501-590`. Looks like a distant detail level or a Nanite fallback **(guess)**. The source files are large enough to hold better ones. Force LOD 0 and check in the LOD view. |
| E2-07 | 5 | R/06_bin_003, R/05_cabinet_003, R/02_bench_003 | The bin is a black faceted bucket with white paper "rocks" hovering over a black hole. | A crumpled liner full of soft paper and torn targets. | `range_set_dressing.py` `floor_things()`: each ball is a 5-ring, 9-sided lathe. Use a crumpled-sheet mesh, 25 or more pieces resting on each other, and lift the fill to the rim. |
| E2-08 | 5 | R/09_rear_right_003 | The spent-brass bucket is full of flat shards lying on a smooth brown dome. | Hundreds of open, hollow cases with rims and dark mouths. | Same function: 110 solid 7-sided cylinders over a lathe dome. Make one real case (rim, groove, hollow), instance 400 from a settled pile, drop the dome. |
| E2-09 | 5 | M/26_soda_002, M/27_soda_close_003 | The soda machine's whole front print is upside down. | Upright graphics. | `motel_exterior.py`, about line 592, uses pitch -90 with art already turned in `lf_props_exterior.py` `soda()`. Use pitch +90, or turn the art the other way. |
| E2-10 | 5 | M/60_room_bed_003, M/62_room_quilt_003 | The quilt is covered in lens-shaped blisters that ignore the flower print. Reads as embossed rubber. | Thin, pilled polyester with stitched lines and soft folds. | `T_R205_Bedspread_D` and its normal: remove the lens pattern, stitch a wide diamond or channel, cut strength by about 80%, add a fuzz term. |
| E2-11 | 5 | M/01_lot_still_072, M/35_road_003, M/46_far_east_003, M/55_deck_out_003 | The desert reads as snow. It is brighter than the sky above it (grey 41 against 31) and ends in a ruler-straight edge. | Wet dirt at night is darker than a town-lit sky and fades out. | `Ground` in `motel_exterior.py:320`: darker tint, less wet sheen, more haze at distance, brush and low rises to break the horizon. |
| E2-12 | 5 | M/38_diner_005, M/39_diner_near_003, M/46_far_east_003 | Far buildings are plain boxes with flat white window rectangles. | Frames, blinds, lit interiors, gutters, fixed signs. | Room-interior (parallax) window material, 3 or 4 facade kits with trim, varied window brightness and colour. |
| E2-13 | 4 | M/27_soda_close_003, M/08_car_plate_003, M/42_sky_005, M/01_lot_still_072 | Almost no visible rain outside: a few long scratches near lamps, none in the weapon beam. | Dense short streaks in every light cone, near drops out of focus. | `BuildRain`: 5-10 times more drops, shorter, lit by lamps and the weapon light, plus a near layer. |
| E2-14 | 4 | M/30_lamphead_004, M/42_sky_005, M/37_gas_station_005, M/31_rain_lamp_090 | Street and lot lamp heads float. The pole narrows to a point and no arm is visible, even in a brightened crop. | Arm, bracket and housing lit by their own spill. | Thicken the arm to 8 cm or more, let the head light it, reduce the glow in front of it. Why the arm vanishes is a **(guess)**. |
| E2-15 | 4 | M/24_ceil_fluo_003, R/12_fixture_close_002, M/30_lamphead_004, M/02_lot_ground_002 | Nothing ever clips. Tubes, lamps and the beam centre stop at 245-250. | Real bodycam blows out 0.1-2.3% of the frame. | Raise the output white point in the film curve or grade so light sources reach 255. Check that the grain or lens pass does not scale white down. |
| E2-16 | 4 | M/82_bath_door_003, M/87_bath_tub_003 | The shower curtain shows the slab grid and looks like stone cloth. | Thin, half-see-through vinyl with mildew at the hem. | After E2-01, a two-sided translucent material, hem weights, real rings. |
| E2-17 | 4 | M/63_room_night_002, M/61_room_pillow_003, M/80_room_dark_060 | Pillows and sheet show joints and grit. The sheet looks like sand dunes. | Creased cotton, yellowed seams, fine weave. | After E2-01, finer fold normals and a cotton weave at real scale. |
| E2-18 | 4 | M/90_bath_floor_003 | The floor towel is a flat square with rope-like tubes on it, some with saw-tooth edges. | One crumpled cloth with terry loops and soft peaks. | Replace `R205_FloorTowel` with a simulated cloth mesh and a terry normal. |
| E2-19 | 4 | M/69_room_ptac_003, M/74_room_carpet_003 | The room's heater unit is a stone block with joints and speckle. | Cream enamel, dented grille, dusty fins, controls behind a flap. | After E2-01 (`Beige`), add control panel, label and grille dust. |
| E2-20 | 4 | M/82_bath_door_003, M/91_bath_ceiling_003, M/85_bath_mirror_000 | Painted wall, ceiling and door in the bathroom are large cracked slabs. | Smooth gloss paint, roller texture, mildew near the tub. | After E2-01 (`BathPaint`, `DoorPaint`), add mildew and drips. |
| E2-21 | 4 | M/76_room_closet_003, M/77_room_trash_003 | Microwave and mini fridge look carved from concrete. | Plastic and enamel, door seal, glass door, buttons. | After E2-01 (`Enamel`), model the seal and keypad. |
| E2-22 | 4 | M/69_room_ptac_003, M/70_room_curtain_003 | The room curtain's hem is a row of saw teeth. | A curved, level, stitched hem. | Curtain mesh: 4 times the columns, rounded pleats of varied width, a flat hem band. |
| E2-23 | 4 | M/32_dumpster_002, M/33_dumpster_close_003 | The same flame-shaped orange rust appears three times on the dumpster. | Rust starts at seams, dents and the base. | `motel_exterior.py:507` places one image three times (`DumpRust_0..2`). Make 3 darker images placed on real seams. |
| E2-24 | 4 | M/12_car_front_003 | Headlights are opaque black patches. | Clear lens, reflector and bulb, flash-back from the beam. | Restore the glass and lamp materials. Check which slots `car_material` overrides. |
| E2-25 | 4 | M/08_car_plate_003, M/10_car_glass_002, M/15_sedan2_003 | "Wet" paint is patches of glitter. No drops, no runs. | Separate beads, streaks down the sides, water sheets on glass. | `T_Ext_Beads_N` replaces the orange-peel normal. Use a bead mask with roughness at 3-8 mm drop size, plus a run layer. |
| E2-26 | 4 | M/35_road_003, M/46_far_east_003, M/40_tree_002 | Trees are lollipops: round crowns of separate floating leaves, one kind, evenly spaced. | Branching, dense clumps, gaps, mixed kinds. | `motel_exterior.py:383-390` cycles 3 meshes at 900 cm steps. Use scanned desert trees, cluster them, remove half. |
| E2-27 | 4 | M/41_scrub_003, M/46_far_east_003 | Scrub is one pale plastic grass fountain that does not sit in the ground. | Woody, dry, varied brush with litter at its base. | One mesh (`SM_Shrub`) with `shadow=False`, line 395. Use three meshes, shadows on near the lot, sink 3 cm. |
| E2-28 | 4 | M/03_puddle_near_003, M/05_kerb_003, M/02_lot_ground_002 | Puddles are small ragged black blots with cut-out edges. | Wide shallow pools in low spots with a damp halo and rain rings. | Drive them from the lot's height, blend wetness over 20-40 cm, animate rings. |
| E2-29 | 4 | M/02_lot_ground_002, M/34_dumpster_ground_003, M/04_stripe_003, M/36_kerb_road_002 | Asphalt looks like wrinkled leather with a plastic sheen. | Separate stones in binder, dull when damp, shiny only where water pools. | Scanned asphalt at true scale, less normal strength, stones visible in colour as well as height. |
| E2-30 | 4 | M/18_door101_002, M/22_wall_lower_002, M/56_door_up_002 | The doors are cracked plaster, not painted steel or wood. | Brush marks, chips to primer, kick marks, grime at the handle. | Change the door surface in `create_motel_map.py` and keep the crack network for masonry. |
| E2-31 | 4 | M/57_door205_002, M/58_door_push_090 | Open door 205 is a wall-thick slab of cracked green plaster. | A 4.5 cm leaf with latch plate, weather strip and hinges. | Thinner mesh with edge hardware and its own edge material. |
| E2-32 | 4 | M/65_room_tv_003, M/66_room_dresser_003 | TV static is a regular diagonal dot grid. | Random specks changing every frame, scan lines, phosphor glow. | Replace the repeating pattern with per-frame hash noise at 480 lines plus rolling bars. |
| E2-33 | 4 | M/85_bath_mirror_002 | The bathroom mirror frame is 97.5% black although a light strip hangs above. | A mirror light lights the face and wall. | The strip flickers off in this shot. Keep a lit minimum, or let exposure adapt. |
| E2-34 | 4 | M/84_bath_sink_003, M/85_bath_mirror_000 | The mirror shows a blurred, headless officer shape. | A sharp, slightly dirty reflection with head and camera. | Roughness near 0 with a smear mask. Show the full third-person body to reflections. |
| E2-35 | 4 | R/33_berm_003, R/32_far_back_002 | The bullet trap is black (87% and 68% of the frame). Brightened, it is a smooth grey sheet. | Chewed rubber granules, bullet dust, a torn lip. | `create_range_map.py`: the berm is one plain box and the deflector one thin plate. Use a sloped granule mesh with scatter, and one working lamp over it. |
| E2-36 | 4 | R/27_baffle_003, R/28_baffle_under_002, R/31_far_lane_003 | Overhead baffles are a checkerboard of foam squares with stepped, torn edges and gaps. | Plywood, rubber or steel panels with seams, hangers and bullet marks. | Continuous panels with 1 or 2 seams, chains or brackets, fewer and deeper ridges. |
| E2-37 | 4 | R/04_boxes_002 | Cartons are solid blocks with a dark unreadable smear for a label. | Flaps, gaps, crushed corners, printed text. | `floor_things()`: chamfered box plus label quad. Model the flaps and redo the "box" art at 4 times the size. |
| E2-38 | 4 | R/13_booth_003, R/15_divider_close_003, R/18_bracket_003 | Lane dividers repeat the same white chips, straight scratches and grey patches in the same places. | Each booth worn by different shooters. | Offset or pick the wear image per divider in `Set_DividerWear`. |
| E2-39 | 4 | R/20_target_close_002, R/19_downrange_003, R/13_booth_003 | Targets are spotless and identical: no holes, staples or tape. | Patched, shot-up paper. | Three used-target images with holes and pasters, staples at the corners, a small tilt each. |
| E2-40 | 4 | M/51_stairs_climb_090, M/51_stairs_climb_060 | Step noses are wavy, as if melted, with the same damage on every step. | Straight nosing with individual chips. | Straight noses, damage map offset per step, displacement limited to chips. |
| E2-41 | 4 | M/47_stair_003, M/48_stair_side_002, M/49_stair_under_003 | The stair side wall tiles plainly: matching vertical dark bands and a horizontal seam. | No visible repeats. | Texture bombing, or a second unrelated dirt layer 6-10 m wide. |
| E2-42 | 4 | M/04_stripe_003, M/23_walk_floor_003, M/54_deck_floor_003, R/22_target_stand_003 | The light at the feet is a small white disc with almost nothing around it. | Hot centre, wide spill to 60-70 degrees, bounce off the ground. | Two-cone light or a measured light profile with a softer outer cone and stronger first bounce. |
| E2-43 | 4 | M/64_room_lamp_003 | Near the lamp, the lit shade is darker (grey 101) than the wall behind it (189). | The shade is the brightest thing there. | Translucent two-sided shade with a glow tied to the bulb. |
| E2-44 | 4 | M/80_room_dark_060, M/81_room_lighton_002 | The weapon light makes no visible difference: the room looks the same with it off and on. | Switching it on should change the whole room. | Same camera in both shots. Check that it switches and where it points, then raise it against the lamps. |
| E2-45 | 4 | M/74_room_carpet_003, M/60_room_bed_003 | The carpet is a regular black lattice with no pile and no wear. | Matted path from door to bed, burns, lint. | Lift its colour out of black, remove the grid, add a traffic mask and edge dirt. |
| E2-46 | 3 | M/17_facade_005, M/51_stairs_climb_150 | Outside wall stains are crisp nested rings, like map contours. | Soft runs below leaks with one darker tide line. | Blur the inner edges, keep one tide line, align to gravity. |
| E2-47 | 3 | M/79_room_lightoff_004, M/73_room_ceiling_003 | The room's ceiling stains have the same contour rings and stop dead at tile edges. | A soft brown edge and a sagging board. | Paint 2 or 3 stain images per tile and sag those tiles. |
| E2-48 | 3 | R/11_ceiling_003, R/34_far_look_back_003 | One ceiling stain shape repeats on the range and ignores the tile joints. | Leaks follow joints. | Rotate, scale and swap images. Place them by joints. |
| E2-49 | 3 | M/71_room_wallpaper_002, M/79_room_lightoff_004 | Peeled wallpaper is grey felt with a crisp outline and loose curls floating off it. | Torn paper core, paste residue, curls attached along one edge. | Attach flaps to the tear edge, add a white torn rim and paste stains. |
| E2-50 | 3 | M/67_room_table_002, M/68_room_chair_003, M/77_room_trash_003 | Wood panelling repeats the same orange scratches on each board. | Printed-grain panels with a few odd gouges. | Offset UV per board, separate scratch decals, less saturation. |
| E2-51 | 3 | M/66_room_dresser_003 | Dresser fronts have streaked, stretched grain. | Laminate at the right scale with chipped edges. | Fix the UV scale on the drawer fronts, add edge wear. |
| E2-52 | 3 | M/72_room_picture_003 | The painting is blurred and its frame is blotchy brown camouflage. | A sharp cheap print, moulded frame, glass glare. | A 1024 px art region and a plain wood or gilt material. |
| E2-53 | 3 | M/63_room_night_002, M/64_room_lamp_003 | The telephone keypad is blank. | Digits, buttons, message lamp, room card. | Redo that label area and check its UVs. |
| E2-54 | 3 | M/65_room_tv_003, M/66_room_dresser_003 | The bright TV throws no visible light on the dresser or bag. | A flickering blue-grey wash. | The light `R205_CRT` exists. Raise it and flicker it with the static. |
| E2-55 | 3 | M/84_bath_sink_003, M/87_bath_tub_003 | Wall tile joints are black and too thick, and every tile is perfectly flat and equal. | 2-3 mm grout, uneven tilt, some cracked. | Thinner, lighter grout, small random tilt and tone per tile. |
| E2-56 | 3 | M/90_bath_floor_003 | Floor tiles look like embossed leather in the beam. | Smooth glaze with fine scratches. | Cut the normal strength and keep relief at the joints only. |
| E2-57 | 3 | M/86_bath_toilet_003 | The toilet bowl is a black hole with no water seen. | Water surface, stain ring, reflection. | Add a water plane and shade the bowl. |
| E2-58 | 3 | M/87_bath_tub_003, M/88_bath_curtain_003 | No shower head, tap or overflow is seen at the tub. | A spout, lever and shower head. | Add fittings on the wall the tour sees. |
| E2-59 | 3 | M/87_bath_tub_003, M/90_bath_floor_003, M/82_bath_door_003 | Shadow edges in the bathroom are coarse speckle. | Smooth soft shadows, with sensor noise even over the frame. | More local shadow rays or a smaller source (`SMRT.RayCountLocal=2` in `DefaultEngine.ini`). |
| E2-60 | 3 | M/67_room_table_002, M/69_room_ptac_003 | The table cuts into the heater. | Furniture stands clear. | Table bounds start at x 1639, the heater's end at 1646, and they overlap in y. Move the table 12 cm. |
| E2-61 | 3 | M/77_room_trash_003 | The bin bag is a black blob with gold foil glints. | Stretched film over lumps, a knot, sharp creases. | New mesh with object lumps, film roughness near 0.3. |
| E2-62 | 3 | M/76_room_closet_003 | Hangers are identical and the shelf is empty. | Mixed, bunched, one fallen, a spare blanket. | Vary turn, gap and type. Add 2 items. |
| E2-63 | 3 | M/74_room_carpet_003, M/58_door_push_018 | Floor litter has no contact shadow. | A dark contact line, sinking slightly into the pile. | Enable contact shadows on those meshes, sink 3-5 mm. |
| E2-64 | 3 | M/61_room_pillow_003, M/62_room_quilt_003, M/60_room_bed_003 | The mattress edge is jagged and the quilt's corner is pulled into a spike. | Rounded piped edge, folded corner. | More segments on the edge, weld and relax the quilt corner. |
| E2-65 | 3 | M/78_room_smoke_003, M/79_room_lightoff_004 | The smoke detector is a plain disc. | Vents, seam, red LED, yellowed plastic. | Model the vents and add the LED. |
| E2-66 | 3 | M/07_car_wheel_003, M/15_sedan2_003, M/17_facade_005 | Wheel arches are visibly polygonal. | A smooth curve with a lip. | As E2-06. |
| E2-67 | 3 | M/07_car_wheel_003 | The tyre does not flatten, and wheel and disc are clean. | A bulge at the ground, brake dust, wet grime. | Sink and deform 1-2 cm, dust mask in the wheel. |
| E2-68 | 3 | M/08_car_plate_003, M/12_car_front_003 | One car's front and rear plates differ in colour and ageing. The state name is cut at the top. | Matching plates, full text, frame and screws. | Make both from one image and shrink the art 8% inside the plate. |
| E2-69 | 3 | M/12_car_front_003 | The front plate hangs below the bumper. | A plate screwed to the bumper. | Fix the plate offset for that model. |
| E2-70 | 3 | M/11_car_interior_003 | The interior is pale, empty and untextured. | Fabric weave, dash, belts, litter. | Full-detail interior, darker, with 3 or 4 items. |
| E2-71 | 3 | M/09_car_side_003, M/14_pickup_side_002 | Paint is dull grey up close with no lamp reflections. | Sharp lamp streaks over clear coat. | Clear coat on, roughness near 0.05 under the dirt. |
| E2-72 | 3 | M/17_facade_005 | The mirror's shadow on the pickup door is saw-toothed. | A smooth outline. | Cast the shadow from a finer detail level. |
| E2-73 | 3 | M/08_car_plate_003 | The rear wiper is broken fragments. | Arm and blade. | As E2-06. |
| E2-74 | 3 | M/35_road_003, M/36_kerb_road_002 | No lane or edge markings are visible on the road. | Worn yellow centre, white edge, patches. | Add worn line decals and tar seams. |
| E2-75 | 3 | M/35_road_003, M/36_kerb_road_002 | The road kerb is a flat black ribbon. | Cast concrete with joints, gutter and silt. | Real profile with 3 m joints and a wet gutter. |
| E2-76 | 3 | M/01_lot_still_072, M/25_post_003 | The lot shows no cracks, patches, drains or rubbish in the wide view. | Crack network, sealed seams, butts, a drain. | 15-20 decals and a drain at a low spot. |
| E2-77 | 3 | M/04_stripe_003, M/06_under_car_002 | Parking lines fade evenly. | Worn through where tyres cross. | Wear mask by tyre track. |
| E2-78 | 3 | M/37_gas_station_005 | The gas station is a box on posts with no pumps visible. | Pumps, canopy lights, a price sign on a pole. | Add 2 pumps, canopy lamps and a visible sign pole. |
| E2-79 | 3 | M/38_diner_005, M/39_diner_near_003 | The diner's sign says open 24 hours but the building is dark, and the bright sign lights nothing. | A lit counter and glow on wet ground. | Light the windows and put a light at the sign. |
| E2-80 | 3 | M/40_tree_002, M/46_far_east_003 | The sky is smeared purple blotches. | Even low cloud glowing over the town. | Softer, larger clouds in a neutral colour, with dither. |
| E2-81 | 3 | M/28_ice_003 | The ice machine is a concrete box with a flat sticker. | Metal body, hatch, chute, vents. | After E2-01, model the hatch, handle and grille. |
| E2-82 | 3 | M/27_soda_close_003 | Soda lettering is pixelated and the front is dead flat. | Sharp backlit panel, buttons, coin slot, flap. | 2048 px art, modelled buttons, slot and flap. |
| E2-83 | 3 | M/21_ac_unit_003, M/23_walk_floor_003 | Outdoor heater units are speckled stone boxes with joint lines. | Aluminium louvres with lint and drip stains. | As E2-01, plus a louvre mesh. |
| E2-84 | 3 | M/16_suv_003, M/52_walkway_002 | Window blinds repeat the same dark missing band. | Bent, tangled or missing slats, different per window. | Two more blind variants, random per window. |
| E2-85 | 3 | M/23_walk_floor_003, M/54_deck_floor_003 | The walkway is clean two-tone checker paving, bone dry beside a storm. | Bare or painted concrete, wet footprints, a wet outer edge. | One poured surface with a wet edge mask and foot traffic. |
| E2-86 | 3 | M/43_roofline_003, M/17_facade_005 | Wall lamps are featureless white discs. | Housing, cage or lens, dead flies. | Model a housing and light only the bulb. |
| E2-87 | 3 | M/51_stairs_climb_120, M/51_stairs_climb_090 | Hand-rail pieces end in mid-air or overlap. | Welded joints, returned ends. | Rebuild the corner as one swept tube. |
| E2-88 | 3 | M/51_stairs_climb_150, M/53_rail_003 | Bright white slots show along the deck edge between the balusters. | A dark slab edge. | Light leak or a lit slab face **(guess)**. Check the deck edge for a gap and darken its paint. |
| E2-89 | 3 | M/47_stair_003, M/48_stair_side_002 | Treads do not meet the side beam and leave a ragged fringe. | Welded or cast-in treads. | Extend the treads 2 cm into the beam. |
| E2-90 | 3 | M/51_stairs_climb_090 | An orange stain ends in a straight rectangular edge. | No visible border. | Fade the decal image to nothing before its border. |
| E2-91 | 3 | M/45_back_lot_003, M/44_side_wall_002 | The back lot is empty and black with one blurred pale blob. | Fence, meters, pallets, one poor lamp. | 5 or 6 props and a dim lamp. |
| E2-92 | 3 | M/33_dumpster_close_003, M/34_dumpster_ground_003 | Rubbish bags have hard white squares on them and the card scrap is a flat rectangle. | Film glints and sodden, bent card. | A better bag normal. Bend and fray the card. |
| E2-93 | 3 | M/55_deck_out_003, M/25_post_003 | The motel sign's lettering cannot be read and its supports are crude. | Legible tubes or letters, some dead, on a steel frame. | Bigger letters, less glow, a modelled frame. |
| E2-94 | 3 | R/02_bench_003 | The bench looks like raw fibreboard and its brace floats, touching no leg. | Varnished slats, worn edges, screws, feet. | `range_set_dressing.py:258-259`: grain along the slats, brace joined to the legs, feet. |
| E2-95 | 3 | R/04_boxes_002, R/02_bench_003 | Two pale ribbed tubes lean by the bench with no caps, label or print. | Cardboard posting tubes with caps and tape. | Add caps and a spiral seam, use a smooth card surface. |
| E2-96 | 3 | R/07_clock_003 | Notices have rows of dashes for text, and one notice appears twice. | Real small print, pins. | Write real text at 2048 px, three different sheets, pins at the corners. |
| E2-97 | 3 | R/26_wall_grazing_003, R/09_rear_right_003, R/05_cabinet_003 | Block wall pits look like worms. In raking light they and the joints stand out from the wall. | Irregular pores that sink in, recessed joints. | Try flipping the normal map's green channel **(guess)**, halve its strength, offset it per block. |
| E2-98 | 3 | R/08_door_side_002, R/09_rear_right_003 | The extinguisher has no label, gauge or pin, and a square strap round a round body. | Label, gauge, pin, tag, round band. | Lines 263-266: add a label wrap, gauge and pin, make the band a ring. |
| E2-99 | 3 | R/08_door_side_002, R/07_clock_003 | The door closer's arm is not joined to its body. | Two linked arms at a pivot. | Lines 219-220: the two arm pieces sit above the body and do not meet it. |
| E2-100 | 3 | R/08_door_side_002 | A thick black line runs up the room corner like a cable. | A tight corner with a mortar or caulk joint. | Close the gap where the two walls meet, or soften the contact shading there. |
| E2-101 | 3 | R/18_bracket_003 | Shelf brackets are thin cards with floating orange discs for bolts. | Folded steel with hex heads. | Add 4 mm thickness and a return flange, seat hex bolts on the face. |
| E2-102 | 3 | R/16_divider_foot_002, R/17_mat_close_003 | Divider foot plates are bright loose cards lying on the mat. | A steel plate bolted to concrete with the mat cut round it. | Drop them to the floor, add bolts, dull the surface. |
| E2-103 | 3 | R/25_wall_post_003, R/35_dark_off_010 | Side wall panels have a leather grain and hover without a mount. | Plate or rubber on posts or brackets. | Plain steel or rubber surface and 2 posts each (`SideBaffle`, `create_range_map.py:160`). |
| E2-104 | 3 | R/23_wall_block_003, R/25_wall_post_003 | White comet-shaped scratches repeat over the panels. | Impact marks with a centre and lead smear in random sizes. | Scatter 4 to 6 separate impact decals. |
| E2-105 | 3 | R/17_mat_close_003, R/13_booth_003, R/29_floor_joint_003 | The floor is nearly clean: some black specks, hardly any brass. | Brass swept into corners and lying ahead of the line. | 150-300 instanced cases, dense at the walls and the line. |
| E2-106 | 3 | R/21_target_edge_003, R/29_floor_joint_003, R/31_far_lane_003 | The same oil stain shape recurs down the range. | Scuffs and lead dust, not oil. | Remove most and add dust drifts along the walls. |
| E2-107 | 3 | R/22_target_stand_003, R/20_target_close_002 | Target stands are blotchy clean board with no joints or damage. | Shot-up timber, sandbags, screws. | Wood grain, splintered holes and a foot joint. |
| E2-108 | 3 | R/37_dark_turn_060, R/39_dark_light_on_003 | With the lamps off, the weapon light is a flat dim patch without a hot centre. | A white-hot core that lights the lane by bounce. | Raise its strength at 5-25 m, narrow the inner cone. |
| E2-109 | 2 | R/16_divider_foot_002 | A pale halo follows the boot on the mat. | A dark contact shadow. | Reduce sharpening or the screen-space reflection there **(guess)**. |
| E2-110 | 2 | R/13_booth_003, R/06_bin_003 | A dark outline runs round bright objects. | Real cameras sharpen too, but thinner. | Lower the sharpening radius to about 1 px. |
| E2-111 | 2 | R/10_floor_back_003, R/16_divider_foot_002 | Carpet runners are flat pictures without thickness. | An 8-10 mm edge with a shadow, one curled corner. | Thin mesh with a bevelled edge. |
| E2-112 | 2 | R/05_cabinet_003 | The cabinet has no hinges, dents or stickers. | Hinges, dents, labels, rust at the base. | Add hinge knuckles, one dent, two stickers. |
| E2-113 | 2 | R/08_door_side_002, R/07_clock_003 | The EXIT sign hangs over a door marked "RANGE CONTROL". | The exit door says exit. | Change the door sign. |
| E2-114 | 2 | R/22_target_stand_003, R/21_target_edge_003 | Distance lines are even yellow tape, unnumbered and unworn, and run under the stands. | Painted lines with numbers, worn in the lanes. | Number stencils and a wear mask. |
| E2-115 | 2 | R/07_clock_003, R/19_downrange_003 | A notice says the lane 2 target carrier is out of order, but the range has no carriers. | Overhead rails with trolleys. | Change the text, or add 6 rails. |
| E2-116 | 2 | R/24_wall_base_002, R/09_rear_right_003 | A dark smear of one height runs along the wall foot. | Broken splash and mop marks. | Vary its height and strength with noise. |
| E2-117 | 2 | R/11_ceiling_003, R/12_fixture_close_002 | Ceiling lamps ignore the tile grid. | Fittings replace tiles or hang on hangers. | Snap them to the grid or add hangers. |
| E2-118 | 2 | R/36_dark_hold_003, R/37_dark_turn_060 | Switched-off lamp lenses look tan-pink. | Grey-white plastic, dust, dead insects. | Neutral lens colour and a dirt mask. |
| E2-119 | 2 | M/24_ceil_fluo_003 | The walkway tube has four mirror-symmetric blotches and no conduit. | Dark ends, dust, wiring. | Asymmetric dirt and a conduit. |
| E2-120 | 2 | M/19_door101_handle_003, M/18_door101_002 | Door hinges are flat brown rectangles and the number plate is a rust blot. | Knuckles, screws, stamped digits. | Hinge mesh and a cleaner plate. |
| E2-121 | 2 | M/29_lampbase_003 | The lamp base has no bolts, cover plate or wet line. | Anchor bolts, hand-hole, splash dirt. | Add four bolts, a plate and a damp band. |
| E2-122 | 2 | M/43_roofline_003 | Roof edge and walkway ceiling are blank planes. | Gutter, downpipe, drips, cobwebs. | Gutter with drip lines and patchy paint. |

122 findings. Objects that share the E2-01 cause are listed one by one because each needs its own material after the swap.

## Ten fixes that raise the score most per hour of work

Hours are estimates.

1. Replace `DefaultDiffuse` with a true white texture in all four scripts and rebalance tints (E2-01, 02, 16, 17, 19-21, 81, 83): about 2 h.
2. Stop the rain indoors and raise its density outside (E2-03, 13): 2-3 h.
3. Flip the label U direction and turn the soda art (E2-04, 09): 1 h.
4. Cars: correct colour parameter and full detail level (E2-05, 06, 24, 66, 72, 73): 2-4 h.
5. Let light sources reach pure white, widen the weapon light's spill and check that it switches (E2-15, 42, 44, 108): 2 h.
6. Darken the desert and hide the horizon line (E2-11): 1 h.
7. Quilt, curtain hem and towel meshes (E2-10, 18, 22): 3-4 h.
8. Range bin, brass bucket and loose brass on the floor (E2-07, 08, 105): 3 h.
9. Break up the copies: dumpster rust, dividers, stairs, side wall, stains (E2-23, 38, 40, 41, 46-48): 3 h.
10. Light and reshape the bullet trap, shoot up the targets (E2-35, 39): 3 h.

The next blocks are the far buildings (E2-12), trees and brush (E2-26, 27) and the asphalt (E2-29), each a day or more.

## Not checked

- **Motion:** judged from stills. Rain movement, flicker, shimmer and ghosting were not judged.
- **Editor:** what `DefaultDiffuse` really contains, the cars' active detail level and paint parameters, and the saved rain-shelter tags need a look there.
- **The fourth car up close:** M/16_suv_003 shows a wall and window instead.
- **Target faces up close:** R/20_target_close_002 and R/21_target_edge_003 look past them. Holes were judged from about 5 m.
- **Berm, back lot, scrub and mirror in proper light:** too dark to judge fully. Some were read from brightened crops.
- **Unidentified:** a blue-grey shape at the top left of M/58_door_push_036, probably the officer's sleeve, and a dark shape at the left of M/15_sedan2_003.
- **References:** compared with the numbers in `real_stats.txt`, the text of `References.md`, two sheets of real footage and one sheet of a commercial game, not with every reference image.
