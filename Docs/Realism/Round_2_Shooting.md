# Round 2: shooting test

Judged from the stills and sound of both shooting tours in `Saved/Playtest/Realism_R2`. `R/` = `range_shoot/frames`, `M/` = `motel_shoot/frames`, `.png` left off.
Bar: 100 = real bodycam footage of a real pistol with the craft of the best shooters up close, 80 = top AAA release, 50 = decent indie game.
The decided look (fisheye, crushed blacks, grain, cool grade, little motion blur, no foreground blur) is not marked down, only its execution.
Environment faults are in `Round_2_Environment.md` and are not repeated. Falls, bodies and movement belong to the physics test.
A cause marked **(guess)** was not proved. Causes without that mark were read in the source file or log named. Nothing was run, built or opened in the editor. Suggested values are starting points, not tested ones.

## Scores

| Area | Score | Why |
|---|---|---|
| Muzzle flash and light | 24 | A flat vector star with knife-sharp points. Its light bleaches whole walls to paper white, then the picture blinks a second time. |
| Smoke | 18 | Six fast rounds leave clear air. When smoke does show, it is a solid pale worm. |
| Recoil and camera | 25 | The same 4 to 5 pixel nudge every shot. The arms do not absorb anything. |
| Gun model and slide | 14 | A torn black lump with no sight picture and no readable slide. Indoors it points at the player's own face. |
| Hands and sleeves | 18 | Two inflated rubber tubes fill half the picture, with plastic fingers behind them. |
| Reloads and handling | 8 | No magazine is ever seen, the gun freezes for over a second, and the draw shows nothing. |
| Brass | 35 | Size and speed are right. The case is a plain tube on a copied path and leaves almost nothing on the floor. |
| Impacts, indoors | 6 | 24 rounds were thrown away by the server: all 19 in room 205 and 5 at the range. The ones that count leave specks. |
| Impacts, outdoors | 18 | Sparks on the car and a few chips. Dust rises from a puddle, a tyre lets bullets through, no clear hole could be found. |
| Breakable things | 8 | One car window vanished without a crack. Lamp, TV, mirror, pillow, curtain and toilet could not be hit at all. |
| Gun sound | 42 | The best part: right peak level and timing. But there is a hole behind the crack, and recordings repeat. |
| **Overall shooting** | **19** | Shooting does not work in the main room, and where it works it looks like a prototype. |

**What already works:** brass size and launch speed, spark streaks on sheet metal (M/07_car_door_016), the colour of the flash light on the car door (M/07_car_door_001), and the glass crumbs in M/10_car_glass_002. Keep them.

## The lead: can a chest hit be lost behind a hand?

**Confirmed, from code and log.** `ULFBallisticsSubsystem::StepAll` (`Weapon/LFBallistics.cpp`) keeps a `Damaged` list of actors for each bullet. A bullet that meets the hand first hurts the suspect through the hand only. The torso entry that follows is skipped, because the same actor is already on the list. The skipped entry also gives no wound and no torso reaction, since both hang on `ALFTestSuspect::TakeDamage`.

| Shot | Path in the log | Damage given | Health |
|---|---|---|---|
| 1 (R/55_sus_hit1_001) | torso, 490 J | 37 (torso) | 63 |
| 2 (R/58_sus_hits_001) | hand_r, then torso at 380 J | 10 (hand) | 54 |
| 3 (R/58_sus_hits_010) | hand_l, then torso at 440 J | 5 (hand) | 49 |
| 4 (R/58_sus_hits_020) | hand_r and trunk as one 45 cm passage | 28 (hand) | 22 |
| 5 (R/58_sus_hits_030) | hand_l, then torso at 440 J | 5 (hand) | 17 |

Five rounds went through his trunk from about 3 m. He stood there with 17 health, held his arms for 6 seconds, raised his hands and went back to calm.

## Measurements

| What | Measured | Real or wanted |
|---|---|---|
| Rounds the server refused | 5 of 45 at the range, 19 of 49 at the motel (all 19 shots in room 205) | 0 |
| Barrel against view when refused | 117 to 125 deg at the block, 76 and 78 deg at the divider, 159 to 173 deg in room 205 (limit 70) | under 3 deg |
| Flash length | 1 frame, then on many shots a second whole-picture pulse on frame N+3 | 1 frame, no second pulse |
| Size of the second pulse over frame N+2 | +8 to +9 grey levels at the car, door and car window; often missing at the range | 0 |
| Mean grey in the flash frame | booth 68 rising to 80-87; wall in room 205 up to 226; shower curtain 233 | bright, detail kept |
| Glow after a shot in the dark range | 12.8 before, then 80, 39, 45, 32, 25, 21, 18, 16 | dark again in 1 to 2 frames |
| Flame width | about 45 to 250 px | a soft cloud of steadier size |
| Camera kick | 4 to 5 px (about 0.4 deg), back by frame 4, the same each shot | varied, builds in a string |
| Muzzle rise on screen | 6 to 9 px in the sight view, against a profile value of 9 deg | several degrees |
| Case speed | about 4 m/s | plausible |
| Sound peak | 0.79 on nearly every shot | 0.76 to 0.77 (Axon limit) |
| Sound drop, crack (0-10 ms) to 50-100 ms | 16 to 27 dB | 4 and 7 dB in the two shots of clip 06 |

The real sound figures come from two gunshots at 133.6 s and 133.8 s in reference clip 06. That is a tiny sample, and whose gun it was is not known.

## Findings, worst first

Severity 5 = instantly says "game", 4 = obvious on a normal look, 3 = seen when near, 2 = seen when inspected.

| ID | Sev | Where | What is wrong | What reality or a AAA game shows | Fix |
|---|---|---|---|---|---|
| S2-01 | 5 | M/49_sus_aim_001, M/54_sus_more_045, M/66_tv_shot_013, M/79_curtain_shot_066 | In room 205 the officer aims his pistol into his own lens. Muzzle, barrel and weapon light face the player for the whole room. | The gun points where the camera looks. | `LFBodycamCharacter.cpp`, `UpdateHandgunPose`: the aim point comes from a trace out of the camera. If that trace starts inside something, or hits closer than the sights, the barrel turns round. Skip hits with `bStartPenetrating` and keep the aim point at least `SightDistance` + 100 cm along `Look`. |
| S2-02 | 5 | M/51_sus_one_001, M/60_pillow_shot_001 and every room 205 shot; "rejected shot" in `rr_motel.log` | Flash, bang, recoil and case all play, but the server throws the bullet away. Nothing in the room can be hit. | Every shot that bangs hits something. | Follows from S2-01. In `ServerFire_Implementation`, clamp the direction to the allowed cone instead of refusing it silently. Add an automated test that fires once in each room and requires an impact. |
| S2-03 | 5 | Room 205, same frames | What the trace probably starts inside: the room's wall mesh has one solid box round it (comment in `Scripts/lf_collision.py`) and the profile `IgnoreOnlyPawn`, which still blocks view traces. **(guess, strong)** | Wall collision follows the walls. | Set `R205_Room_Walls` and `R205_Room_Trim` to `NoCollision`, since separate wall boxes already exist in `Scripts/motel_room205.py`, or give them complex collision in `Scripts/import_room205.py`. Check in the editor first. |
| S2-04 | 5 | R/58_sus_hits_001, _010, _020, _030; log | Trunk hits behind a hand count as hand hits (see the lead). | A trunk hit counts, whatever the bullet passed first. | `LFBallistics.cpp`, `StepAll`: key `Damaged` by actor and body region, not by actor. Each region applies damage and a wound once per bullet. |
| S2-05 | 5 | R/55_sus_hit1_001-060, R/58_sus_hits_030, R/59_sus_fall_000 | No visible result on his body after five hits: no hole in the cloth, no stain, no mist, no jump of the fabric. Only a tiny white speck near the belt. | A small dark hole, cloth that snaps, a stain that grows. | `LFSuspectWounds.cpp`: check that the W0/D0 garment parameters reach the material he wears. Add a cloth puff and a brief dark mist for Flesh in `LFImpactDebris`, which emits nothing today. |
| S2-06 | 5 | R/38_dark_flash_lit_001, R/12_to_lock_030, R/34_ceil_shoot_001, M/17_puddle_shot_001, M/51_sus_one_001 | The flame is a flat cream paper star with 5 to 9 hard points, like a comic-book "bang". | A soft, uneven ball of burning gas with a white core and an orange edge. | `M_MuzzleStar` (`Scripts/create_muzzle_star.py`): replace the spikes with 8 to 12 soft gas shapes with a falloff and a small core. Keep faded spikes for fewer than 1 shot in 10. |
| S2-07 | 5 | R/07_aim_in_029, R/08_hip_slow_060, R/11_sight_slow_000, M/08_car_door_holes_002, M/23_wall_holes_002 | The gun has a torn, blocky outline that crawls from frame to frame. The hands beside it are smooth. | A clean steel edge. | Cause not proved. Test in this order: motion vectors of `ULFGunMeshComponent` (the pose is copied in `FinalizeBoneTransform`, so last frame's bones may be wrong and TSR rejects the history), then its detail level, then the lens pass. |
| S2-08 | 5 | R/14_reload_lock_014-063, R/16_reload_tac_044, M/32_reload2_001-006 | No magazine is ever visible. None drops, none comes up in the hand, none goes in. | The magazine is the whole point of a reload. | `UpdateReloadMagazines` has all the phases, so check the visibility, scale and place of `HandMagazine` and of the dropped body while filming. Then move `ReloadGrip` so well and new magazine sit inside the frame. |
| S2-09 | 5 | R/08_hip_slow_060, R/12_to_lock_045, M/10_car_glass_000, M/34_night_flash_000 | Two huge swollen sleeves fill the lower half of the picture and hide the grip. They look like inflated rubber. | Slim forearms in creased cloth, the gun as the main subject. | Slim the forearm and cuff by about a quarter in `Scripts/create_uniform_mesh.py`, flatten the sculpted folds, and try `ArmLengthScale` 1.20 to 1.10 in the sight view. |
| S2-10 | 5 | R/22_block_shoot_001/015/030, R/23_block_holes_002 | At the block column the gun is out of sight, the flash comes from the bottom edge, the picture nearly whites out, and all 3 rounds are refused. | Compressed ready, gun in view, the bullet hits the block. | Same code as S2-01. After that fix, keep `WallTuckPitchDeg` (25) plus `ObstructionTiltDeg` (60) under 45 deg together while the trigger is held. |
| S2-11 | 5 | R/31_divider_shoot_001/015, R/32_divider_holes_002 | Two rounds at the booth divider: full flash, no hole, no dust. Refused at 76 and 78 deg. | A hole and chips in the panel. | As S2-10. If the barrel is still too far off the view, block the trigger rather than play an empty bang. |
| S2-12 | 5 | M/51_sus_one_001-066, M/54_sus_more_000-076, M/55_sus_fall_120 | Five shots go off in the same small room and he does not blink, duck, turn or raise his hands. | A flinch within 0.2 s, then hands up or run. | `LFSuspectMind`: add a "shot heard" event by distance that sets `FlinchTarget` and fear, whether or not the bullet landed. |
| S2-13 | 5 | M/66_tv_shot_001, M/69_paper_shot_001, M/73_mirror_shot_001, M/79_curtain_shot_001 | Indoors the flash turns the picture into a blank white sheet. Wall pattern, sleeves and gun vanish. | A strong flash with the pattern of the wall still there. | `LFBodycamSettings.h`: `MuzzleLightCandela` 1500 to about 500 indoors, switched by the same test as `PickFlashShutterMs`. The reversed muzzle (S2-01) makes it worse, so check again after that fix. |
| S2-14 | 4 | M/82_tile_shot_000-066, log t 124.00-126.20 | The two tile shots never fired: no shot in the log, no flash, no sign of an empty gun. | A shot, or a clear click and an empty gun. | Cause not found. The spare magazines may have run out **(guess)**, see S2-32. Make empty readable: slide locked back, click, a movement of the hand. |
| S2-15 | 4 | M/10_car_glass_003, M/04_car_metal_003, M/22_wall_shot_017, M/34_night_flash_032 | Many shots blink twice. Two frames after the flash the whole picture, sky included, turns brighter for one frame. | One flash, then normal or slightly darker. | Measured, cause not proved. Log `AutoExposureBias`, `FlashBand` and the light intensities for frames N to N+5. It also happens with no impact near by. |
| S2-16 | 4 | R/40_dark_flash_001-009, _015-024, _030-039 | In the dark the room keeps glowing orange for about 8 frames after a 1-frame flash. | Black again in the next frame or two. | Lumen history lag **(guess)**. Give the flash light a low `IndirectLightingIntensity` (0.2) and add one cheap fill light for the bounce. |
| S2-17 | 4 | R/40_dark_flash_001/030, R/38_dark_flash_lit_001 | The flash burns the floor and target white, but gun, hands and sleeves stay a black cut-out. | Gun, fingers and cuffs are the brightest things near the muzzle. | `LFMuzzleFlashComponent.cpp`: `SpecularScale` 0.2 to 1, light 5 cm ahead of and above the muzzle, plus a weak second light toward the hands. |
| S2-18 | 4 | R/40_dark_flash_003/004, _017/018, _032/033 | A 9 mm hit on steel over 20 m away makes a glowing ball bigger than the muzzle flash, then blobs of fire. | A grey splash, at most a tiny spark. | `LFImpactDebris.cpp`: spark emissive x400 to x40, 22 pieces to 0-5 on steel, no minimum pixel size for glowing pieces beyond 10 m. |
| S2-19 | 4 | R/09_hip_fast_030, R/12_to_lock_045, M/34_night_flash_016 | After 6 fast rounds the air is clear. | A thin grey veil that hangs in the weapon light for seconds. | `LFGunSmoke.h`: `GunSmokeOpacityScale` 0.25 to 0.6, `HazeOpacity` 0.01 to 0.03, `GunSmokeAlbedoScale` 0.5 to 0.8. Watch for the white orb noted in that file. |
| S2-20 | 4 | M/79_curtain_shot_010/020/026 | The barrel smoke is a solid pale worm with a bright tip. | A faint curling thread, almost transparent. | `LFGunSmoke.h`: `ThreadOpacity` 0.45 to 0.15, `ThreadWidenCmPerSecond` 0.3 to 2, softer card edge, break it up with noise. |
| S2-21 | 4 | R/08_hip_slow_001-004, R/09_hip_fast_001-030 | Camera kick is the same on each shot: 4.5, 4.9, 4.7, 4.5 px, then straight back. No build-up over 6 rounds. | Each shot differs and the body rocks back more as the string goes on. | `LFWeaponProfile.cpp`, pistol: `CameraFlinchDeg` 0.45 to 0.8 with 35% spread, `CameraFlinchRollDeg` 0.2 to 0.5, and carry 30% of each kick into a shot that follows within 0.3 s. |
| S2-22 | 4 | R/28_wood_shoot_000-006, R/12_to_lock_030-036 | The muzzle climbs 6 to 9 px, then settles. The profile says 9 degrees. | The front sight jumps well above the rear and returns in about 0.2 s. | Follow `MuzzleRiseDeg` through `FLFHoldMotion::Apply` and find where the sight view loses it. |
| S2-23 | 4 | R/08_hip_slow_000-004, M/10_car_glass_000-004 | Arms, wrists and cuffs do not react. Only the gun slips a little. | Wrists flip, forearms push back, sleeves shake. | Feed the rearward travel and half the flip into both hand targets and the elbows in `UpdateHandgunPose`. Add a short sleeve wobble. |
| S2-24 | 4 | R/09_hip_fast_000-002, R/11_sight_slow_001-005, M/10_car_glass_001 | The slide never reads as moving. Frames after the shot show a closed gun with a grey broken block on top. | One frame with the slide open. | The cycle lasts 46 ms (`SlideCycleMs`), so at 30 fps one frame should catch it. Make sure the pose of the shot frame is drawn at part travel, then check after S2-07. |
| S2-25 | 4 | R/13_lock_hold_020, R/14_reload_lock_000 | The locked-open slide can hardly be told from a closed one. | Barrel bared, slide back, open port. | Same root as S2-07. Also give the barrel bare steel against the black slide. |
| S2-26 | 4 | R/08_hip_slow_060, R/15_sight_one_040, M/09_car_glass_at_002 | No sight picture: no notch, no post, no dots. The gun is a black tooth that covers the target. | The post sits in the notch, with dots that catch light. | Put the eye on the sight line (`GetSightEye`, `SightViewSightCm`), model clear sights, add white dots. |
| S2-27 | 4 | R/10_sight_in_000-029 against R/08_hip_slow_060 | "Sight in" changes nothing. Plain aiming already uses the sight view. | Two clear stances: chest-height pointing and sighted fire. | `bSightView` is read from the user config and was probably on already **(guess)**. Let the bot set it, and make the two views differ at a glance. |
| S2-28 | 4 | R/01_holster_012, R/02_draw_036, R/04_gun_idle_030 | Holster and draw show no hand and no gun, only a sweep of light on the bench. | Elbow back, gun clears, hands meet, push out. | The poses exist (`Holster`, `Cleared`) but lie below the frame. Raise `HolsterGrip` and dip the chest camera about 5 deg during the draw. |
| S2-29 | 4 | R/14_reload_lock_014-050, R/16_reload_tac_012-044 | The gun hangs still, tilted left, for about 1.3 s. | Constant small movement, the wrist turning the well to the hand. | Add hold sway, a wrist roll and a tug when the old magazine leaves. |
| S2-30 | 4 | R/14_reload_lock_050-063, R/16_reload_tac_044-048 | The left hand comes in from the RIGHT of the gun, open and empty, then jumps through the right forearm in about 4 frames. | It comes from the left hip with a magazine in it. | `MagPouch` is 13 cm left of centre, but the reload pose holds the gun further left on screen **(guess)**. Move `ReloadGrip` right, or the pouch to the left hip, and keep the hand's path left of the grip. |
| S2-31 | 4 | M/71_reload4_001-007 | During the reload close to the wall, gun and hands are gone and the picture stays empty for about 2 s. | The gun pulled close to the chest, still in frame. | `ApplyObstruction` stacks on the reload pose. While reloading, limit the tuck to about 10 cm. |
| S2-32 | 4 | M/58_reload3_000-007 | The third reload shows only the left arm leaving for under a second and coming back. The gun stays still, no magazine shows. | A full reload, or a clear sign that no magazine is left. | The timing fits the "refused reload" pat of 0.9 s in the Ready state **(guess)**. Log every refused reload and show the empty pouch or an officer's word. |
| S2-33 | 4 | R/33_ceil_aim_002, R/34_ceil_shoot_013, R/35_reload_mid_005 | Aiming up, the right sleeve tears into spikes and ribbons across the gun, with black shards in the air. | Cloth that folds. | Skin weights or cloth limits fail at high arm angles **(guess)**. Clamp the elbow and test at pitch +60. |
| S2-34 | 4 | M/13_tyre_001-039, M/14_tyre_after_002, log t 19.33 and 19.80 | Two rounds at the tyre are logged only as hits on the ground behind it. No hole, no hiss, no sag. | A small hole, escaping air, the corner of the car sinks. | Give the wheel meshes the same complex collision as the car body (`Scripts/create_motel_map.py`) and class them Rubber. Then a slow sink and a hiss. |
| S2-35 | 4 | M/17_puddle_shot_001-010 | A bullet into the wet puddle raises a brown dust cloud. No splash, no ring. | A column of water and rings. | The log says Concrete. Add a Water surface to `Classify` from the puddle mask of the lot: no dust, a white splash, a ring decal. |
| S2-36 | 4 | M/28_soda_shot_001/002, M/29_soda_after_002, log t 41.53 | The soda machine is Concrete to the bullet: pale chips, no hole found, light still on. | Punched plastic, a dark hole, the light dies. | `Scripts/create_motel_map.py`, `SodaMachine`: tag it SheetMetal. Add a break state for `Soda_Glow`. |
| S2-37 | 4 | M/10_car_glass_000 against M/11_car_glass_after_045 | The car window shatters in the log, but before and after look the same. No crazing, no rim of crumbs, no pile. | A white crazed sheet, then crumbs on sill and seat. | Show a crazed pane for 0.1 to 0.5 s, then drop it and leave crumbs in the frame. Make the whole pane visible first with dirt and reflection. |
| S2-38 | 4 | M/25_win_shot_001-006, M/26_win_after_000/002 | Two rounds through the motel window show no crack and no clear hole, only one tiny pale dot. The curtain behind does not move. | A hole with long cracks, or the pane falls. The curtain kicks. | The log has glass entry and exit but no shatter line. Register these panes as breakable and enlarge the 9 cm crack decal to about 25 cm. |
| S2-39 | 4 | M/04_car_metal_096, M/05_car_metal_holes_000/002, M/06_car_door_at_000, M/08_car_door_holes_000 | After 7 rounds in pale sheet metal no hole can be found. The gun may hide some. | Black 9 mm holes with bare bright rims and flaked paint. | First aim the bot's "holes" views 15 cm to the side. Then check that the decal shows on car paint and enlarge the bare rim (`SpawnImpactDecal`, SheetMetal 1.5 to 3 cm). |
| S2-40 | 4 | M/22_wall_shot_002-019, M/23_wall_holes_000/002, log t 33.37 | Three rounds into the edge of door 102: a few chips, no visible hole or splinter. | Round holes, torn paint, pale wood. | As S2-39: move the view, then check that the Wood decal shows on the door's material. |
| S2-41 | 4 | R/26_floor_marks_002, R/29_wood_holes_002, M/20_asphalt_mark_002 | Floor hits leave a mark of 5 to 10 px, close to invisible. On asphalt none could be found. | A pale crater a few centimetres wide with dust round it. | `LFImpactDebris` concrete marks: lighter than the floor, with a crater normal and a grey dust ring. |
| S2-42 | 4 | R/34_ceil_shoot_013/026/066 | Two rounds through the ceiling tile (entry and exit in the log) leave a grey smudge and no hole. | A clean dark hole and falling white crumbs. | Check that the decal projects on faces that look down. Add 5 to 10 white crumbs that fall. |
| S2-43 | 4 | R/25_floor_shoot_001-048, R/28_wood_shoot_016/032/048 | The dust puff is a round dark smudge, unlit inside the weapon light, floating beyond the hole for over 20 frames. | Pale dust that shoots up fast, glows in the light and thins out. | `LFGunSmoke.h` dust: lighter colour, lit by the weapon light, `ImpactOpacity` 0.7 to 0.35, `ImpactConeDeg` 40 to 20, start at the hole. |
| S2-44 | 4 | R/55_sus_hit1_001-060, R/58_sus_hits_001-030 | He answers a chest hit by folding his arms, upright and quiet. Shots 2 to 5 barely change the pose. | A jerk, a step back, bending over, knees going. | `LFSuspectMind::Hurt`: add a push from the hit's direction and energy. Each further hit restarts it with more bend. |
| S2-45 | 4 | R/66_body_shot_037; log mood 3, then 2, then 0 | With five holes in him he ends up calm and idle. | He collapses within seconds. | Add blood loss: each trunk hit drains health over time, then knees, then a fall. No way back to Calm after a wound. |
| S2-46 | 4 | R/25_floor_shoot_000-048 | Shots into the floor at his feet get no reaction. | He jumps back. | A near-miss event from `LFBallistics` for impacts within 1.5 m, feeding the same code as S2-12. |
| S2-47 | 3 | R/34_ceil_shoot_013/026 | A large black column cuts through the picture when aiming up. | Nothing in front of a chest lens. | Probably the player's own body **(guess)**. Hide body parts within 12 cm of the lens. |
| S2-48 | 3 | M/19_asphalt_002, M/22_wall_shot_002, M/28_soda_shot_002, R/25_floor_shoot_002 | Chips are the same small white squares on asphalt, door and soda machine, and fade in about 5 frames. | Grey grit, wood splinters or plastic shards that land and stay. | `LFImpactDebris.cpp` draws engine cubes. Make 3 to 4 chip meshes per material, take the colour from the surface, let a third stay for 20 s. |
| S2-49 | 3 | M/07_car_door_002/016/032 | Sparks are long, straight, even lines, some thicker than the case. | Short broken sparks that bend down and die at different times. | Shorter streaks, gravity and drag, varied width and life, width capped at 2 px. |
| S2-50 | 3 | R/19_holes_003, R/20_holes_close_003 | Some paper holes read as black blobs about 3 cm wide (estimated from the picture). | Round holes of about 0.9 cm with a grey ring. | `HoleDiameterCm` is already 0.9, so look at the growth for close groups in `HoleShape`: 0.45 per neighbour to 0.15, `MaxTearScale` 2.4 to 1.5. |
| S2-51 | 3 | R/20_holes_close_003 | One slanted tear of about 6 x 3 cm looks like a cut-out. | A ragged cluster whose single holes can still be told apart. | Join holes with a torn paper mask instead of stretching one ellipse (`OutScale.Y *= 1.25`). |
| S2-52 | 3 | R/08_hip_slow_001-010, R/11_sight_slow_001-010 | The paper does not visibly move when hit. | The sheet slaps back and ripples for half a second. | The flutter exists but `FlutterDeg` is only 0.6. Try 2 to 3. |
| S2-53 | 3 | R/19_holes_003; log | About 16 paper hits in the log, about 6 to 7 separate holes to be seen. | Each round can be counted. | Mostly follows from S2-50. Check `Holes.Num()` against the drawn instances. |
| S2-54 | 3 | R/09_hip_fast_000-030, R/12_to_lock_000-030; log | In each fast string two of the rounds hit the ceiling baffle instead of the paper at 7 m. | A trained officer keeps such a string on a target at 7 m. | The recoil builds up in the bullet's direction but not on screen (S2-22). Tie the two together, or let the barrel return further between shots. |
| S2-55 | 3 | R/09_hip_fast_030, R/12_to_lock_045; log mood 1 | He shields his face whenever the gun points downrange, also when it is aimed at the paper beside him. | He watches, and shields when it swings to him. | Narrow the "gun on him" cone to about 8 deg with a short delay. |
| S2-56 | 3 | R/08_hip_slow_001 | The first shot has no flame and a grey, untextured case. Later shots have both. | The first shot is as good as the rest. | Probably a material or shader loaded on first use **(guess)**. Load both at BeginPlay. |
| S2-57 | 3 | R/08_hip_slow_020, R/12_to_lock_030, M/22_wall_shot_001, M/25_win_shot_001 | Single orange pixels glitter on glove and slide in the flash frame. | Smooth glints. | Undersampled shine from a tiny light **(guess)**. Give the light a `SourceRadius` of about 3 cm and the glove a roughness of 0.6 or more. |
| S2-58 | 3 | M/66_tv_shot_001, M/69_paper_shot_001, M/76_toilet_shot_001 | Flash shadows have a peppered, dithered rim. | A clean shadow edge. | Too few shadow rays for a one-frame light **(guess)**: the project uses 2 rays x 4 samples. Give this light hard shadows. |
| S2-59 | 3 | R/40_dark_flash_001/030, R/38_dark_flash_lit_001 | The flash lights a hard-edged disc of floor. The range behind it stays black. | Light that fades with distance and faintly reaches the far wall. | `MuzzleLightRadiusCm` 500 to 2000. Lower the brightness (S2-13), not the reach. |
| S2-60 | 3 | R/38_dark_flash_lit_001 against R/11_sight_slow_020 | The flame changes size about five-fold from shot to shot. | Duty ammunition varies much less. | `LFMuzzleFlashComponent.cpp`: secondary flash chance 0.35 to 0.1, size factor 2.2 to 1.4. |
| S2-61 | 3 | M/31_post_shot_001, M/28_soda_shot_001, M/10_car_glass_001 | The gun cuts the flame off with a hard edge, so the spikes seem to grow out of the back of the slide. | Flame ahead of the muzzle, its glow spilling round the gun. | Start the planes 2 cm ahead of the muzzle and add a soft halo drawn over the gun's edge. |
| S2-62 | 3 | R/40_dark_flash_002/016/031 | Pale ghost outlines hang round the arms in the frame after the flash. | No afterimage. | Temporal history from the bright frame **(guess)**. Drop the history on that frame, or lower the light (S2-13). |
| S2-63 | 3 | M/34_night_flash_001/015/030 | In the open lot the flash barely lights anything: the mean moves by 0 to 6 grey levels. The rain does not light up. | Rain, ground and sleeves freeze in orange for one frame. | `bAffectTranslucentLighting` is false on the muzzle light. Turn it on for rain and raise the reach (S2-59). |
| S2-64 | 3 | R/40_dark_flash_016/031 | Smoke in front of the muzzle is never lit by the next shot. | Each shot lights up the smoke of the one before. | Same flag as S2-63. Limit the brightness in the smoke material instead. |
| S2-65 | 3 | R/55_sus_hit1_002, R/25_floor_shoot_002, M/04_car_metal_002, M/25_win_shot_002 | The case is a plain tube, with no rim, groove or open mouth. At about 30 px it shows. | A 9x19 case with rim and dark mouth. | `SpawnBrass` uses the engine Cylinder. Make a small lathed mesh. |
| S2-66 | 3 | R/09_hip_fast_002, M/04_car_metal_002, M/19_asphalt_002, M/22_wall_shot_002 | Each case takes nearly the same arc, up and right, seen flat at nearly the same place. | Arcs and spin differ each time. | `BrassEjectSpread` 0.18 to 0.35, random spin on two axes, 25% spread in speed. |
| S2-67 | 3 | R/55_sus_hit1_001, M/10_car_glass_001, M/17_puddle_shot_001 | The case sticks half out of the port in the flash frame while the slide is still shut. | Slide back first, then the case. | Spawn it when the slide passes about 60% of its travel, not in the frame of the shot. |
| S2-68 | 3 | R/18_brass_floor_002 against R/05_gun_down_002 | After about 19 rounds only 3 to 4 faint new cases can be found. None lies on mat or bench. | A clear scatter to the right and behind. | `BrassMaxOnFloor` is 80, so log where the cases come to rest. They may land out of view or fall through. |
| S2-69 | 3 | R/07_aim_in_006-010 | The gun goes from out of sight to full aim in about 4 frames, about 0.13 s. | A push-out of 0.3 to 0.5 s that can be followed. | `AimRaiseSeconds` is 0.35, but most of it happens below the frame. Raise the low-ready pose (S2-70) and slow `SightViewSeconds` 0.2 to 0.35. |
| S2-70 | 3 | R/04_gun_idle_030, R/05_gun_down_002, R/07_aim_in_000 | At low ready nothing of gun or hands is in view. | They sit low in the frame of a chest camera. | Raise `LowReadyGrip` (Z -44) by about 8 cm or flatten `HandgunLowReadyPitch`. |
| S2-71 | 3 | R/14_reload_lock_014-060, M/32_reload2_001-004 | The trigger finger stands off the gun in an "OK" ring for the whole reload. | Straight along the frame. | Add a finger pose for Reloading with the index finger along the slide. |
| S2-72 | 3 | R/14_reload_lock_050 against R/16_reload_tac_044 | Empty and tactical reload are the same movement, about 0.4 s apart. | Tactical keeps the old magazine. Empty ends with the slide going home. | Two pose tracks: the old magazine goes to the pouch, or the thumb drops the slide. |
| S2-73 | 3 | R/14_reload_lock_066-080, M/32_reload2_008 | After the reload the gun snaps to full aim within 4 frames. | Hands settle on the grip, then push out. | `UpdateHandgunPose` starts the re-aim at 0.8 of the reload. Run it at half speed. |
| S2-74 | 3 | R/14_reload_lock_018/057, M/54_sus_more_005 | Glove fingers look like one shiny moulded piece. | Seams, creases, knuckle folds, dull fabric. | `Scripts/create_glove_material.py`: roughness 0.6 to 0.8 and seam normals. Separate the fingers in the mesh. |
| S2-75 | 3 | R/08_hip_slow_060, M/10_car_glass_000, M/26_win_after_002 | The cuff is a smooth inflated ring with no edge, button or stitching. | A flat cuff with a hem and a button. | New cuff in `Scripts/create_uniform_mesh.py` with a 2 mm cloth edge and a stitched normal map. |
| S2-76 | 3 | M/29_soda_after_002, M/58_reload3_000, M/79_curtain_shot_032 | The slide jumps between black and near white with the light, like bare plastic. | Dark steel with a narrow highlight and worn edges. | Slide material: base colour about 0.03, metallic 1, roughness 0.35 to 0.45, edge wear from a mask. |
| S2-77 | 3 | `range_shoot/audio.wav`, shots at 14.53, 21.0, 46.77 s | The crack falls into a hole: 30 to 100 ms after it the level is 20 to 27 dB down, then it comes back up. | The two real shots fall only 4 and 7 dB. | `LFMicChain.h`: `DuckDb` 16 to about 8, `DuckReleaseMs` 330 to 200, so the early echo is heard. |
| S2-78 | 3 | `audio.wav`, shots at 21.0 and 41.47; 58.3, 67.6 and 109.1 s | The same recordings come back: those shots match at 0.89 to 0.98. There are 8 recordings per space. | No two shots are alike. | 16 or more per space, or split crack, body and tail into layers and shuffle them. |
| S2-79 | 3 | `LFSoundSubsystem.cpp`, `SetFor` | Paper, rubber berm and flesh have no hit sound. Five rounds through a man are silent. | A dull slap. | Build three sets: paper snap, rubber thump, body hit. |
| S2-80 | 2 | R/55_sus_hit1_002, R/58_sus_hits_011 | The spinning case is tack sharp in the air. | Slightly smeared at 4 m/s. | Keep the sharp look and add a small streak to the case only. |
| S2-81 | 2 | R/18_brass_floor_002 | The cases placed by the level are nearly black, so new ones look foreign beside them. | Dulled yellow brass. | Give the placed cases the mesh and material of the fired ones. |
| S2-82 | 2 | R/55_sus_hit1_002-004 | A case flies across the suspect without touching him. | It bounces off. | `SpawnBrass` sets the pawn response to Ignore. Let cases touch the suspect but not the shooter. |
| S2-83 | 2 | R/07_aim_in_000-011 | The view changes its angle while aiming, as if the body camera swapped its lens. | A body camera has a fixed lens. | If the sight view stays, move the eye and keep `SightViewFOV` near `FieldOfView`. |
| S2-84 | 2 | R/14_reload_lock_012-050 | The weapon light swings over wall and ceiling while the gun on screen seems still. | Light and gun move as one. | The drawn gun mesh may lag behind its driver **(guess)**: check the tick order in `ULFGunMeshComponent`. |
| S2-85 | 2 | R/08_hip_slow_060, M/04_car_metal_000, M/13_tyre_000 | A bright triangular gap between the forearms shows the floor, as if the officer had no body. | Vest or belly. | Bring the elbows in, or let the front of the vest be seen in the sight view. |
| S2-86 | 2 | M/54_sus_more_005/034, M/66_tv_shot_005 | The weapon light's lens is a flat white rectangle with jagged ends and no glare, though it points into the camera. | A round hot spot that blinds the lens. | A round lens mesh with a bright centre, plus a flare that grows as it faces the camera. |
| S2-87 | 2 | `audio.wav`, 43 of 45 shots | Nearly every shot peaks at exactly 0.79. | Real Axon clips stop at 0.76 to 0.77. | Lower the last clamp in `FLFMicChain::Process` from 0.79 to 0.77. |
| S2-88 | 2 | `Content/LiveFeed/Audio/Impacts` | Drywall, glass, sheet metal, steel and wood have one hit recording each, only changed in pitch by 5%. | Varied hits. | 4 to 6 recordings for each, as concrete has 5. |
| S2-89 | 2 | `LFBodycamAudioSubsystem.cpp`, `OnShot` | A shot triggers one recording and a trigger reset at volume 0.03. There is no slide sound of its own. | The clack of the slide is part of a pistol's voice near the body. | Add a slide layer 20 to 45 ms after the crack, unless the recordings already contain it (not checked). |

**89 findings.** Severity 5: 13. Severity 4: 33. Severity 3: 33. Severity 2: 10.

## The ten fixes that raise the score most per hour

1. **Keep the aim point in front of the sights**, so the barrel can never turn round (S2-01, S2-02, S2-10, S2-11). It is one function, and it makes shooting work indoors again.
2. **Repair the wall collision of room 205** and add a test that fires once in each room (S2-03).
3. **Count damage per body region**, with wounds that show and blood loss (S2-04, S2-05, S2-45).
4. **Let shots and near misses scare the suspect** (S2-12, S2-46).
5. **Replace the star** with soft gas shapes (S2-06, S2-60, S2-61).
6. **Rebalance the flash light**: less bright indoors, more reach, real light on gun and hands, and find the second blink (S2-13, S2-15, S2-17, S2-59).
7. **Find the cause of the torn gun outline** (S2-07). Sights, slide and lock-back all depend on it.
8. **Bring the magazine and the left hand into view** (S2-08, S2-30, S2-31).
9. **Show the recoil that is already simulated** in hands, arms and camera (S2-21, S2-22, S2-23).
10. **Give surfaces the right class and visible marks**: tyre, puddle, soda machine and windows first, then hole contrast (S2-34 to S2-43).

After fixes 1 and 2, record the motel tour again. Nothing in room 205 has been tested.

## What I couldn't check

- **Every target in room 205.** No bullet reached the suspect, pillow, lamp, TV, wallpaper, mirror, toilet or curtain, and the tile shots never fired. How these things break is unknown.
- **The suspect's fall** from a fatal shot. He did not die in either tour.
- **Motel gun sound.** Only the range has a recording, so outdoors against indoors is unjudged. The clips for lot, walkway and room exist but were not analysed.
- **Exact sound delay.** Most cracks sit a steady 30 to 50 ms from the logged time, but recording and game clocks share no mark.
- **Single impact and brass sounds.** They sit under the tails of the gunshots. Faint clicks 0.5 to 1.2 s after some shots could be brass.
- **Many marks outdoors.** The "holes" views point the gun right at the marks and may cover them. S2-39 to S2-41 say "not found", not "absent".
- **Wood at the range and the steel post.** Those shots missed and hit the ground.
- **Real flash and recoil.** The reference clips hold no measurable flash or kick from the wearer's own gun, so those targets come from general knowledge, not from a measured clip.
- **Causes inside assets.** Materials, meshes and collision were not opened in the editor.
