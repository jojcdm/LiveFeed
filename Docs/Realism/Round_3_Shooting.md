# Round 3: shooting test

Judged from the frames of both shooting tours in `Saved/Playtest/Realism_R3`. `R/` = `range_shoot/frames`, `M/` = `motel_shoot/frames`, `.png` left off.
All 34 overview sheets were read and about 200 enlarged crops were made, on both maps, with the frames before, at and after the shots.
Scale: 100 = cannot be told from real footage, 90 = an expert needs time, 80 = the best released AAA games, 65 = good AAA, 50 = decent indie.
The decided look (strong fisheye, crisp shutter, grain, cool grade, crushed blacks, timestamp) is not marked down, only its execution.
How people react to hits and fall is not judged here. Sound was not judged. Nothing was run or opened in the editor, so every fix is a likely one, not a proved one.

## Scores

| Area | Score | Weight | Why |
|---|---|---|---|
| Gun and hands | 42 | 15 % | Right shape and size now, but stair-stepped edges, rubber gloves, and arms that tear into shards near walls. |
| Aiming | 42 | 10 % | The sights line up with the target, but the picture zooms about 1.5 times, which a chest camera cannot do. |
| Recoil and slide | 56 | 15 % | The best part. The slide moves, the muzzle lifts, a fast string climbs. The case leaves too early. |
| Flash, smoke, light | 45 | 15 % | One-frame flash with good warm light. The flame is often missing or looks like a campfire, and there is no smoke. |
| Reloads and handling | 28 | 15 % | The gun hangs still for about 1.4 s, the magazine change is hidden, holster and draw show nothing. |
| Bullet effects, hard materials | 38 | 15 % | Car metal is decent. Dark dust balls, a lamp-like glow on the steel trap, nothing on wet asphalt. |
| Bullet effects, soft and breakable | 24 | 10 % | Curtains turn into blinds, the glass hole is a grey cut-out, wood gets white tiles. |
| Image quality of the moving gun | 38 | 5 % | Saw-tooth outline in nearly every frame, flickering slide top in reloads. |
| **Overall shooting** | **40** | | Weighted average of the rows above (39.9), rounded. |

Round 2 gave 19. The step up is real: shots now land, the slide can be read, the second flash pulse is gone and holes can be seen.

**What already works, keep it:**
- The flash lasts one frame. On most shots the mean grey is back within 1 to 2 levels on the next frame.
- The warm flash light on bench, floor, gloves and car (R/08_hip_slow_001, M/04_car_metal_001), and the flash covering only part of the picture, as a rolling shutter does (R/66_body_shot_015).
- Muzzle rise in the sight view (R/11_sight_slow_002) and the climb in a fast string (camera about 16 px up over six rounds in R/09_hip_fast).
- Sparse dark holes in the paper targets, where the shots went (R/20_holes_close_003).

## What this round could not judge

- The motel tour stops at `60_pillow_shot_004`, so everything after the first pillow shot is missing. **Lamp, TV, paper on the wall, mirror, toilet, shower curtain and bathroom tile have no frames and are not in the score.**
- The range tour stops at `66_body_shot_040`.
- Several shots missed what the step was made for, by the log: "tyre" and "puddle" hit asphalt, "wood" hit the concrete floor, "post" hit the lot, "wall" hit the door frame, "block" hit the rubber side panel first. So **tyre, steel post and block wall were not tested**. Move those aim points before the next round.

## Measurements

| What | Measured | Wanted |
|---|---|---|
| Width of the 7 m target, hip against sights | about 78 px and 120 px (1.5 times) | the same |
| Gun held still in the lock reload | frames 14 to 57, about 1.4 s | no still stretch over 0.2 s |
| Camera kick, hip | 4 to 5 px up, nearly the same each shot | varied, a little more |
| Camera kick, sights | 8 to 12 px | fine |
| Mean grey, dark range, shot 1 | 12 before, 103 at the shot, then 21, 19 and 16 | dark again at once |
| Frames with the steel glow after one shot | at least 2 (003 and 004), remains in 005 | 1, and far smaller |

## Findings

Worst first. 5 breaks the illusion at once, 4 plain to any viewer, 3 seen when looking, 2 small, 1 nitpick.

| ID | Sev | What is wrong | Evidence | The real thing | Likely fix |
|---|---|---|---|---|---|
| S3-01 | 5 | Shooting the motel window swaps what is behind it. Full curtains become horizontal blinds in a single frame. | M/25_win_shot_000 against M/25_win_shot_001, stays in M/26_win_after_002 | The same curtain stays, with a small hole and a twitch of the cloth. | The broken-glass material or mesh carries its own fake interior. Make the broken state copy the unbroken pane's interior setting, or change only the crack layer. |
| S3-02 | 5 | The arm breaks up when the gun is close to a wall or points up. The sleeve fills a third of the picture as flat facets with black torn shards. Looking up, a black blade runs from the arm to the top of the picture. | R/23_block_holes_002, R/34_ceil_shoot_010, R/34_ceil_shoot_028, R/33_ceil_aim_002 | An arm stays an arm. The shooter pulls the gun in when there is no room. | Limit the arm solver at steep pitch and at short range, pull the gun back to a close ready pose before the wall, hide faces behind the camera plane, and check the sleeve weights at the elbow and shoulder. |
| S3-03 | 4 | Going to the sights zooms the whole picture about 1.5 times, and the bench in front of the shooter drops out of view. | R/10_sight_in_000 against R/10_sight_in_005, back again in R/17_sight_out_003 | A body camera is fixed to the chest. Its view never changes. Only the arms and gun come up. | Keep field of view and camera place fixed. Raise the gun in front of the lens, and add only a little chest movement. |
| S3-04 | 4 | In a reload the gun hangs in the air, almost still, for about 1.4 s. The forearms hide the magazine well, so no magazine is seen going in. Empty and part-full reloads play the same motion. | R/14_reload_lock_014 to 057, R/14_reload_lock_063 and 066, R/16_reload_tac_013 to 042 | Constant small movement: wrist turns, old magazine drops, left hand goes to the belt, seats the new one with a push that moves the gun, slide goes home. | Re-time to remove the hold, add gun shake and a seating bump, lower the left elbow so the well can be seen, and make two separate motions. |
| S3-05 | 4 | Holster and draw show nothing. No hand, arm, gun or body shift in two seconds each, only the light patch on the bench changes. | R/01_holster_000 to 060, R/02_draw_000 to 060, R/02_draw_020 | A draw shakes a chest camera. The shoulder drops, the support hand comes to the chest, the gun comes up through the bottom of the picture. | Play a real draw motion with elbow and hand in view and a few degrees of chest roll. |
| S3-06 | 4 | Concrete and ceiling dust is a smooth dark grey ball in the middle of a white light beam. It looks like a smudge on the lens, floats above the hit and grows. | R/25_floor_shoot_001 to 024, R/28_wood_shoot_002, R/34_ceil_shoot_002 | Dust in a weapon light is brighter than the floor. It is a ragged, fast jet from the hit point that thins out in under a second. | Light the dust with the weapon light and flash, use a pale colour, a torn texture with several small puffs, and start it at the hit with speed along the surface normal. |
| S3-07 | 4 | A bullet on the steel trap makes a round glowing ball with a lit bar under it. It looks like a table lamp being switched on at the far end, for two frames or more. | R/40_dark_flash_003 and 004, R/40_dark_flash_018, R/38_dark_flash_lit_004 and 018 | A tiny short spray of sparks, or nothing visible at that distance. | Cut the impact light to about a tenth, limit it to one frame, remove the glow sprite, and scale it with bullet energy. |
| S3-08 | 4 | The hole in the window is a flat grey cut-out shaped like a small aeroplane. The cracks are a regular spider web of even thin lines. The slats behind it have no damage after two rounds. | M/26_win_after_002 | A round hole with a white crushed ring, dense short cracks near it and long uneven ones further out. Plain thin glass often falls out in pieces. | Make a real hole mask with a frosted ring, build cracks with varied width and length, let some pieces fall, and put a hole in what is behind. |
| S3-09 | 4 | The near front window of the shot car shows no glass. No reflection before, no crack, hole or shatter after three rounds. Loose crumbs appear in the air from nowhere. | M/09_car_glass_at_002, M/10_car_glass_002, M/10_car_glass_017, M/11_car_glass_after_030. The log shows no glass hit on this car. | A side window turns white with thousands of small cracks, then falls out as crumbs and leaves a rim in the frame. | Check that this pane exists, draws and is in the bullet path. Add the states whole, crazed and fallen. |
| S3-10 | 4 | The first bullet in the rubber divider leaves an upright brown splintered wound about four rubber studs tall with a white oval across it. The second adds another brown lump. It looks like a sticker of broken bark, and is there in full in the flash frame. | R/31_divider_shoot_001, 002 and 016, R/32_divider_holes_002 | Rubber closes to a small dark pucker, perhaps with a torn lip. The wood inside is not seen. | Choose the mark from the first layer hit only. One small mark per bullet, a few millimetres wide, and do not stack the marks of the inner layers on the face. |
| S3-11 | 4 | Bullet marks on the wood panel in the room are pale, nearly square tiles in a neat group. | M/54_sus_more_021 and 033, M/56_sus_walk_005 | A dark small hole with a few light splinters along the grain. | New decal with a dark centre about 9 mm wide, splinters turned to the grain, random turn and size, and a lower brightness. |
| S3-12 | 4 | Shots into wet asphalt and at the edge of the puddle do nothing that can be seen: no splash, spray, grit or mark. | M/17_puddle_shot_000 to 012 and 080, M/19_asphalt_002, M/20_asphalt_mark_002 | A tall thin jet of water and mist, rings on the puddle, and a pale chipped crater in the asphalt. | Use a wet-ground effect wherever the puddle mask or rain wetness is high, and a larger, lighter crater decal. |
| S3-13 | 4 | The gun's outline is a saw-tooth. Steps of one to two pixels run down both sides of the slide and frame, plain at full size and worse against the light. | R/07_aim_in_029, R/08_hip_slow_000, M/04_car_metal_000, M/34_night_flash_000 | A soft, clean edge with slight lens blur and compression, the same as the rest of the picture. | Give the gun and arms stable motion vectors and anti-aliasing, then apply the fisheye on a picture drawn larger. Check that sharpening does not run on the raw edge. |
| S3-14 | 4 | Hands and sleeves look like rubber. The gloves are smooth with large wet highlights, no seams, weave or wrinkles. The cuffs are wide smooth tubes with a dark round stain, and folds look pressed in. | R/11_sight_slow_000, R/13_lock_hold_010, R/14_reload_lock_009, R/18_brass_floor_002 | Glove fabric with stitching, creases at each joint, dull palms. A cuff with ribs or a button, fitting the wrist. | Raise roughness, add fabric detail and seam normals, narrow the cuff, remove the baked stain, and add wrinkle maps at knuckle and wrist. |
| S3-15 | 3 | The top of the slide turns white and flickers with dotted and striped noise while it turns in a reload. | R/14_reload_lock_014, 042 and 046 | Dark steel with one steady soft highlight that slides along it. | Filter roughness from the normal map, lower the fine serration strength, and set a higher minimum roughness for the slide. |
| S3-16 | 3 | The case is already out sideways while the ejection port is still shut. The slide is seen open only a frame later. | R/08_hip_slow_001 against 002, R/11_sight_slow_001, M/22_wall_shot_001 | The slide opens first and throws the case up, right and back as it opens. | Start the case from the slide position, not from the trigger event, about 10 to 15 ms later. |
| S3-17 | 3 | The light of the flash comes without a flame on many shots. The bench or the door is fully lit and the muzzle is clean. | R/08_hip_slow_001, R/09_hip_fast_005, M/10_car_glass_001, M/13_tyre_001 | The light and the flame belong together in the same frame, or both are weak. | Use one random strength for both, and tie the light level to the visible flame. |
| S3-18 | 3 | When the flame is seen in the dark it is a set of upright, licking tongues, like a small campfire, sharp and detailed. | R/40_dark_flash_001 and 015 | A burnt-out soft ball or short star, yellow-white, with bloom that hides the gun's front. The one-frame flash in reference clip 06 is a round glare without inner detail. | Use a short burst shape along the barrel, overexpose it, and let the lens bloom and the sensor clip take away the detail. |
| S3-19 | 3 | No gun smoke can be made out after six fast rounds, nor after the long string to slide lock. | R/09_hip_fast_030 and 040, R/12_to_lock_036 and 045 | A thin grey haze that drifts from muzzle and port, clear in a weapon light, and builds up indoors. | Add faint lit smoke for each shot that adds up and lasts two to four seconds, stronger in the light beam. |
| S3-20 | 3 | The weapon light burns a flat white disc into near surfaces. Bullet marks inside it cannot be seen. | R/29_wood_holes_002, M/20_asphalt_mark_002, M/23_wall_holes_002, M/27_soda_at_002 | The camera lowers its exposure. The centre is bright, but texture stays, and the surroundings go darker. | Meter on the hot spot, lower the centre strength, and use a softer shoulder in the tone curve. |
| S3-21 | 3 | Holes in car paint are thick white flakes with two small dots, like popcorn. After a few hits they merge into one white lump, without any dent. | M/05_car_metal_holes_002, M/08_car_door_holes_002 | A clean dark hole, a thin bright ring of bare metal, a shallow dent that bends the reflection. | Shrink the bare-metal ring to 2 to 3 mm, darken the hole, and add a dent in the normal map about 25 mm wide. |
| S3-22 | 3 | Sparks on car and drink machine are many long, straight, needle-thin lines of even brightness, for nearly every bullet. | M/07_car_door_002 and 016, M/04_car_metal_002, M/28_soda_shot_002 | Pistol bullets on thin car steel make few or no sparks. Those that show are short, uneven and curved, and fade along their length. | Fire them on about one hit in four, with fewer pieces, shorter life, and a fade from hot to dull along the streak. |
| S3-23 | 3 | The gun shows almost no surface. Slide, frame and back plate are one dark brown-black block with little wear, no markings and no difference between steel and plastic. | R/11_sight_slow_000, R/13_lock_hold_010, M/22_wall_shot_005 | Satin steel over dull textured plastic, light wear on edges, visible serrations. | Split the materials by roughness, add edge wear and fine marks, and put a soft fill on the gun from the room's light. |
| S3-24 | 3 | The sight picture is blocked. The front sight cannot be told from the rear one at rest, and the gun's back covers the chest of the target. | R/11_sight_slow_000, R/10_sight_in_029 | From the chest the gun is seen from below or behind, not as a clean picture. If sights are shown, the front post stands in the notch with light on both sides. | Raise the front sight to the notch, add light gaps and a painted dot, and turn the gun slightly. |
| S3-25 | 3 | Chips from metal and wall hits are large flat white flakes. Some hang in the air as bright dots. | M/05_car_metal_holes_002, M/23_wall_holes_002, M/10_car_glass_033 | Tiny bits, mostly too small and fast to be seen. | Cut their size to a third, use the colour of the hit surface, and let them tumble and settle. |
| S3-26 | 2 | Every case leaves in almost the same flat pose and passes nearly the same place, as a plain tube with little rim. | R/08_hip_slow_002, M/07_car_door_002, M/17_puddle_shot_002, M/19_asphalt_002 | Each one spins differently, and the path scatters by a hand's width or more. | Widen speed, angle and spin, add the extractor groove, mouth and a trace of soot. |
| S3-27 | 2 | With only the weapon light on, gun and hands are a flat black paper shape. | R/38_dark_flash_lit_000 and 006, M/34_night_flash_005 | Light thrown back from floor and targets gives a weak edge to slide and knuckles. | Add a weak bounce light tied to the surface in the beam. |
| S3-28 | 2 | In the flash frame the gloves show gold speckled noise instead of smooth light. | R/11_sight_slow_001, R/12_to_lock_030 | Even, warm, slightly blown light. | Draw the flash light without ray-traced sampling on the arms, or use more samples in that frame. |
| S3-29 | 2 | Recoil from the hip moves camera and arms by the same few pixels each time. Cuffs and sleeves do not ripple. | R/08_hip_slow_001 to 005 and 020 to 025 | Each shot differs, the forearms take the push, the cloth shakes. | Add random side kick and roll, and a short soft-body wobble on cuff and sleeve. |
| S3-30 | 1 | Thin straight bright lines appear over the muzzle in some flash frames, like pencil strokes. | R/40_dark_flash_001 and 030 | Burning grains are short and scattered. | Shorten them and vary the direction. |

## Count

Severity 5: 2. Severity 4: 12. Severity 3: 11. Severity 2: 4. Severity 1: 1. Total 30.

## What would raise the score most

1. **Arms and handling** (S3-02, 03, 04, 05, 14): arms that never tear, a fixed chest view, a reload without the freeze, and a visible draw.
2. **Impacts that fit the material** (S3-01, 06, 07, 08, 10, 11, 12): keep the curtain, then replace the dust ball, steel glow, glass hole, divider wound and wood tiles, and add the wet-ground splash.
3. **Gun image and flash** (S3-13, 15, 17, 18, 19): clean edges, a steady slide highlight, a burnt-out flash tied to its light, and smoke that builds up.
