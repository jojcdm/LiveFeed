# Round 2: physics test

Judged from the frames and the capture logs in `Saved/Playtest/Realism_R2`. Frame names leave off `.png`. Prefixes:
`R/` range, `RM/` range_move, `RS/` range_shoot, `RX/` range_extra, `ME/` motel_env, `MR/` motel_room, `MX/` motel_extra, `MS/` motel_shoot (each `<route>/frames/`).
Bar: 100 = real bodycam footage with the physics of the best current games, 80 = top AAA release, 50 = decent indie game.
The decided look is not marked down. Faults already in `Round_2_Environment.md` and `Round_2_Shooting.md` are left out.

**How it was measured.** Frames are 1/30 s apart, so 30 frames are 1 s of game time. Officer position and speed come from the log (body position, no camera bob). Camera turning was measured in the picture by tracking points from frame to frame, at 10 pixels per degree. The six real police clips were measured with the same script: 243 windows of 3 s.

**(guess)** marks a cause that was not proved. Causes without it were read in the file named. Nothing was run or built, so suggested values are starting points, not tested ones. Distances and angles taken from pictures are estimates. Figures for real people are general knowledge, except where the police clips are named. `range_shoot` and `motel_shoot` were used for movement and bodies only, not for the hand-hit and room 205 bugs fixed since.

## Scores

| Area | Score | Why |
|---|---|---|
| Falls | 24 | No more sit-up, but the dead man squats on his own feet for 0.7 s, then tips over in slow motion. |
| Hit reactions | 10 | One canned bow with the feet nailed down. Nobody staggers, steps or loses balance. |
| Body after death | 14 | Three pistol rounds move nothing, then a walking boot throws the leg about like an empty sleeve. |
| Living suspect | 26 | Sway is the right size, but he holds a pose like a shop dummy and has no body to bump into. |
| Player movement | 20 | A basketball player's jump, stairs taken at 5 steps a second, and stops within two frames. |
| Player body and arms | 15 | Usually there is no body. Looking down shows a black dome, stretched legs and bare skin through the knee. |
| Body camera motion | 44 | The best part. Standing and walking are believable. Running and impacts are far too gentle and too smooth. |
| Doors, cloth, furniture | 6 | Nothing can be moved. The only moving door opens by itself. |
| Small objects | 15 | Only fresh cases and the dropped magazine have physics, and feet pass through both. |
| Collision | 12 | The officer walks through a living man, with the lens inside his hoodie. |
| **Overall physics** | **18** | A camera gliding through a set that is glued down. The bodies are nearly the only thing that moves, and they move wrongly. |

**What already works, keep it:** gravity is right (972 cm/s² measured in RM/19_jump). The fall starts on the frame after the shot. The head rises about 5 cm at most on the way down, so the old sit-up (R0-04) is gone. Step rates match real officers: about 1.8 steps/s walking, 3.5 sprinting. Standing camera sway matches the stillest real windows.

## Camera measured against real police clips

Turning speed of the picture, RMS in degrees per second.

| | Left-right | Up-down | Roll | Share of up-down energy above 4 Hz |
|---|---|---|---|---|
| Real, stillest windows (7) | 1.4 | 0.9 | 0.6 | not measured |
| Game, standing (RM/05_head_fall, R/47_range_idle) | 0.6 to 1.2 | 0.9 | 0.4 to 0.9 | 3 to 7 % |
| Real, walking, straighter half (13) | 20.4 | 11.9 | 10.7 | 8 % (all 27 walking windows) |
| Game, walking (RM/21_walk) | 9.6 | 11.8 | 5.2 | 3 % |
| Real, running-like windows (12) | 92 | 52 | 25 | 31 % |
| Game, sprint (RM/26_sprint) | 38.8 | 22.0 | 9.4 | 7 % |

The real windows were picked by rhythm, not by eye, and include some steering. Read the running row as "about twice the game", not as an exact target.

## Findings, worst first

| ID | Sev | Where | What is wrong | What reality or a AAA game shows | Fix |
|---|---|---|---|---|---|
| P2-01 | 5 | RS/67_body_kick_016 to _027; log | The officer walks straight through a living man. Speed stays 125 cm/s all the way. | Contact at arm's length, both men rock, the officer stops. | The `LFTestSuspect.cpp` constructor sets the mesh to block everything, yet the log shows no stop. The cause may be the officer Blueprint's capsule **(guess)**. Give the suspect his own upright capsule, radius 34, half height 88, blocking Pawn. Switch it off in `GoRagdoll`. |
| P2-02 | 5 | RS/67_body_kick_018 to _025 | The lens goes inside his hoodie: hollow cloth, an open waistband and plain black for 8 frames. | A camera never enters a person. | In `LFBodycamRigComponent.cpp` the lens sweep uses `ECC_Camera`, which the suspect ignores (`LFTestSuspect.cpp:46`). Add a second sweep against `ECC_PhysicsBody`. |
| P2-03 | 5 | R/33_suspect_shoot_000 to _020, MR/08_sus_one_000 to _066 | Feet never leave the floor on any hit. No step, no stagger, no shift of weight. | People hit in the trunk step back or sideways, buckle, catch themselves or sit down. | `ALFTestSuspect::StartReaction` simulates only the part that was hit, never the pelvis. Add 4 to 6 stagger step clips chosen by bullet direction, moving 20 to 60 cm, under the physical layer. |
| P2-04 | 5 | R/33_suspect_shoot_032 to _054 | After the fatal hit he folds to a deep squat and balances there for about 0.7 s, dead, on both feet. | A body without muscle tone passes through a squat without stopping. | `LFSuspectFall.cpp`: `lf.SuspectFallLimp` 0.35 to 0.08, `lf.SuspectFallBrake` 9 to 4, thigh brake 1.0 to 0.4, spine 1.3 to 0.6. Let tone fade over 0.35 s, not 0.9. |
| P2-05 | 5 | R/33_suspect_shoot_054 to _080 | He then tips over in slow motion. Shot to floor takes about 2 s. | About 0.8 to 1.2 s for a limp collapse from standing. | As P2-04. Add a test: pelvis below 35 cm within 1.2 s. |
| P2-06 | 5 | RM/14_body_shot_000 to _056 | Three rounds into the dead body: no jolt, no cloth movement, nothing. | A small local twitch and a jump of the cloth. | `ALFTestSuspect::TakeDamage` returns early when he is dead, after adding the wound. Before that return, wake the body and call `Kick` with 60 to 90 cm/s on the part hit. |
| P2-07 | 5 | RM/16_body_push_020 to _045 | Walking into the body throws the lower leg up to the officer's thigh. It ends standing upright beside his knee. | 82 kg of dead weight. A foot nudges a limb a few cm, and the officer trips or steps over. | Stop the officer's capsule from pushing the ragdoll. Push only with small foot spheres, and cap limb speed from such contact at 80 cm/s. |
| P2-08 | 5 | RM/16_body_push_004 to _044; log | The officer's speed does not change at all while wading through a body. | He slows, lifts his feet, or stops. | Overlap test against the ragdoll: cap speed at 60 cm/s while inside it. |
| P2-09 | 5 | RM/19_jump, RS/70_jump; log | A standing jump of 127 cm with 1.02 s in the air. | 35 to 45 cm and about 0.55 s for an officer in boots, vest and belt. | `LFBodycamCharacter.cpp:79` says 380, but the log shows 500 at take-off, so the officer Blueprint probably replaces it **(guess)**. Set `JumpZVelocity` to 280 in `BP_LFOfficer_GASP`. |
| P2-10 | 5 | ME/77_room_trash, MX/23_bed_push, R/47_range_idle_000; code | Not one loose prop in the world moves. Bottles, litter, chair, boxes, bin and phone are fixed. | Best games let dozens of small things roll, tip and slide. | In the game code only cases, the magazine and the suspect use `SetSimulatePhysics`. In `motel_room205.py`, `lf_room205_smalls.py` and `range_set_dressing.py` make 20 to 40 light props Movable, with real mass, asleep at start. |
| P2-11 | 5 | ME/58_door_push_000, MS/46_door_slow_000; code | Door 205 stands open while the officer is still outside. It opens on distance, with no hand and no push. | Hand on the knob, latch, push, and the door leads the body. | `LFMotelAmbience.cpp`, `TickDoors`: it triggers at `DoorPushDistanceCm` 150. Use 75 plus forward input, or a use key, with a hand reach. |
| P2-12 | 5 | ME/51_stairs_climb_031 to _110; log | Stairs taken at full walking speed: 16.7 cm up every 5 to 6 frames. That is about 5.4 steps a second. | About 2 steps a second, with a hand on the rail. | Cap speed on stairs at 45 to 55 cm/s. Detect them by two step-ups within 0.5 s. |
| P2-13 | 4 | MX/08_lotman_hits_029 to _032 | His head snaps from hanging down to up and sideways in 3 frames, about 60 to 90 degrees. | The head drops and lags behind the chest. | Physics may start from a different pose than the one on screen **(guess)**. In `GoRagdoll` copy the last shown pose into the bodies first, and use neck brake 0.6 for the first 0.2 s. |
| P2-14 | 4 | MX/11_lotman_walk_000; log "head 41 cm up" | The lot man dies sitting folded up and stays that way. | A limp trunk rolls off the hips to one side. | Drop the brake to 0.03 after 1 s in `SetBrake`. Add a small sideways torque while the head is over 25 cm up. |
| P2-15 | 4 | MX/11_lotman_walk_000 to MX/12_lotman_body_000 | That seated body is flat on its back after one walking bump. | It would take a hard shove with both hands. | As P2-07. |
| P2-16 | 4 | MR/14_sus_look_000 to _002; log "head 28 cm up" | The dead man's head is held in the air on a stiff neck beside the bed. | The head is the first thing to hang. | `SetBrake`: neck to 0.02 after 1 s. Check that the neck limits allow about 60 degrees forward and 45 sideways. |
| P2-17 | 4 | R/37_suspect_body_000 to _002 | The final pose is a bridge: hip and thigh arched up, one leg floating with a shadow gap, only the shoe tip down. | Every heavy part lies on the floor. | Do not let the body sleep until pelvis, both thighs and chest touch something. |
| P2-18 | 4 | MR/11_sus_more_042 to MR/12_sus_fall_110; log | The body keeps creeping for seconds and stops only because a 7.0 s timer freezes it. | Still within about a second of landing. | `FLFSuspectFall::Tick`: from 1.2 s raise angular damping from 1.4 to 8 and linear from 0.05 to 2 over 0.5 s. Keep the timer as a fallback. |
| P2-19 | 4 | R/34_suspect_down_000 to _056 | One leg slowly straightens by itself on the floor for about 2 s. | Dead legs do not extend. | As P2-18. |
| P2-20 | 4 | R/33_suspect_shoot_054 to _080, MR/11_sus_more_010 to _042 | No hand ever goes out to meet the floor. | People still conscious reach down and land on a hand or an elbow. | Blend an arm reach to the ground point for the first 0.4 s, unless the head or neck was hit. |
| P2-21 | 4 | R/33_suspect_shoot_076 to _080 | No impact at the end. Head and shoulder arrive softly, with no knock and no small bounce. | The skull hits and rebounds 1 to 3 cm, and the limbs slap down a moment later. | Restitution is 0 everywhere in `LFSuspectFall.cpp`. Give the head 0.15, and lower the brake so speed survives to the floor. |
| P2-22 | 4 | RM/04_head_shot_001 to _007 | Shot in the head with his hands up, he falls with the arms still raised. | Arms drop at once and trail the body. | For a Head hit, upper arm brake 0.22 to 0.05 and forearm 0.10 to 0.03. |
| P2-23 | 4 | R/33_suspect_shoot_000 to _020, MR/08_sus_one_000 to _066 | Every wound gets the same answer: both hands to the belly, trunk straight ahead. | The hand goes to the wound, and the trunk twists away from the push. | `LFSuspectMind.cpp`, `Tick`: the hand target is clamped to 14 cm sideways and 110 to 134 cm high. Widen it to 24 cm and 60 to 160, and add 15 to 25 degrees of twist by side. |
| P2-24 | 4 | RS/59_sus_fall_000 to _118 | Bent over and hit, he stays in one pose for 4 s. His upper body drifts about 2 to 3 cm. | Gasping, rocking, knees giving way, looking up. | Let the knees sag over 2 to 6 s, deepen the breathing, and change the pose every 0.8 to 1.5 s. |
| P2-25 | 4 | MX/08_lotman_hits_010 to _029 | After two chest hits he stands folded and quite still for 0.6 s. | The second hit drives him back or down. | From the second trunk hit on, force a stagger or a drop to one knee. |
| P2-26 | 4 | RM/26_sprint, R/39_sprint | The sprint camera turns less than half as fast as real running footage (table above). | A violent, ugly swing with a horizon that is never still. | In `DA_Bodycam`: `ExternalSprintChestFollow` 0.55 to 1.0, `SprintTwistScale` 0.7 to 1.3, `SprintRockPitchDegrees` 5 to 8. Scale `ExternalLayerScale` 0.2 up to 0.5 at sprint only. Then measure again. |
| P2-27 | 4 | RM/26_sprint, RM/21_walk | The bob is a clean wave with almost no shake above 4 Hz (table above). | Each heel strike rattles the mount for a few frames. | `FireFootstep`: add a 9 to 12 Hz ring of 0.3 degrees walking and 1.2 sprinting, gone in 0.15 s. Vary its size by 40 % from step to step. |
| P2-28 | 4 | RM/19_jump_030 to _045 | Landing from 1.27 m gives one 3 degree dip in one frame, then a slow drift back. | A hard double jolt, bent knees, and a view that drops 20 to 30 cm. | `AddLandingImpact` only turns the view. Add a vertical spring with about 0.04 cm of drop per cm/s of fall speed, and 2 to 4 degrees of roll. |
| P2-29 | 4 | RM/43_wall_sprint_043 to _060; log | Sprinting into a block wall: 600 to 0 cm/s in 2 to 3 frames, no hands, no rebound. | Arms come up, the shoulder hits, and he bounces back 20 to 40 cm. | On a blocking hit above 250 cm/s: 60 to 90 cm/s of rebound and an arms-up pose for 0.5 s. |
| P2-30 | 4 | RM/22_walk_stop; log | After the key is let go he walks on at 100 cm/s for 0.35 s, then drops 100, 33, 0 in two frames. | One settling step, about 0.4 s, with speed falling evenly. | Braking probably comes from the officer Blueprint **(guess)**. Use `BrakingDecelerationWalking` 300 and a friction factor of 0.5. |
| P2-31 | 4 | RM/27_sprint_stop; log | A sprint loses its last 416 cm/s in about 2 frames. Part of this is the booth post. | Three or four braking steps over 1.5 to 2 m. | Sprint braking of 350 to 450 cm/s². Repeat the test in an open lane. |
| P2-32 | 4 | RM/48_shelf_jump_000 to _039, RS/88_vault | He floats over the waist-high bench in a plain jump, 105 cm up, without touching it. | Hand on the bench, hip over, boot scraping. | A vault exists (`TryVault`), but both logs show a jump arc instead. Log which of its tests fails. The clear line above the bench may be blocked by the booth or the lane sign **(guess)**. |
| P2-33 | 4 | RM/48_shelf_jump_006 to _009 | In that jump the view goes into the hanging lane number 4 and is past it a frame later. | The sign hits him and swings on its chains. | Give the sign a collision box, 0.5 kg and two hinged chains. It is placed by the range scripts **(guess)**. |
| P2-34 | 4 | RM/45_target_bump_045 to _075 | Walking into the paper target stops him dead. Paper, card and thin legs do not move. | The whole stand rocks, slides or falls over. | `LFRangeTarget.cpp`: every part is `BlockAll` and fixed. On contact tilt the stand pivot 5 to 15 degrees, and tip it over above 150 cm/s. |
| P2-35 | 4 | RM/50_brass_kick_012 to _056; code | A boot steps among the cases and none moves. | Cases skitter and ring at each step. | `SpawnBrass` makes cases ignore Pawn, and the cases placed by the level are fixed. Add foot spheres of 6 cm radius that push objects under 0.2 kg. |
| P2-36 | 4 | RM/21_walk, RM/26_sprint, RM/19_jump, RM/43_wall_sprint | Walking, sprinting, jumping and hitting a wall, no arm or hand ever enters the picture. | Running officers' hands and forearms flash through the lower edge. | At sprint bend the elbows to 90 degrees and bring the hand 25 cm ahead of the chest, so it shows for 3 to 5 frames a stride. |
| P2-37 | 4 | RM/40_gun_wall_016 to _040 | Near a wall the arms vanish and the gun stands alone for a moment. Then all is gone while its light stays on. | Elbows fold, the gun comes to the chest, sleeves fill the lower edge. | `WallTuckOffsetCm` (-24, 0, -8) and `WallTuckPitchDeg` 25 move it out of view. Try (-16, 0, 2) and 45, so gun and hands stay in the lower third. |
| P2-38 | 4 | RM/16_body_push_024 to _028 | His own thigh swells to nearly half the picture as the leg steps up onto the body. | A knee rises to belt height at most. | The foot placement probably treats the body as a step **(guess)**. Ignore simulated bodies in the foot trace and limit foot lift to 22 cm. |
| P2-39 | 4 | RS/85_feet_strafe_025 to _030 | Stepping sideways, the thigh stretches into a long wide wedge. | Leg length stays the same. | Limit foot reach to 0.97 of leg length and shorten the side stride to 45 cm. |
| P2-40 | 4 | RS/84_feet_walk_026 to _049, RS/76_lean_r_030 | Looking down shows a smooth black dome with small feet under it. No vest edge, belt or pouch. | Vest hem, belt gear, and shirt folds that move with each breath. | Fit a vest and belt mesh to the first-person body and hide the bare belly part under it. |
| P2-41 | 4 | MX/12_lotman_body_001 | The officer stands with his boot inside the dead man's crotch and thigh. | Boots rest beside or on a body. | The officer's legs have no contact with the ragdoll. Use the foot spheres from P2-35 and push the feet out of bodies. |
| P2-42 | 4 | RM/16_body_push_006 to _012 | The boot passes into the shin and calf before the leg starts to move. | Contact first, then movement. | As P2-41. |
| P2-43 | 4 | MR/17_pillow_shot_000 to MR/18_pillow_after_029 | The pillow is shot and keeps its exact shape. No dent, no puff, no shake. | The pillow jumps, a hole puckers, fibres float for seconds. | In the hit handler play a 4-frame squash on the pillow and add 10 to 20 slow fibres. |
| P2-44 | 4 | MR/36_curtain_shot_000 to MR/37_curtain_after_029 | The shower curtain takes a string of shots and hangs the same after it, with no ripple to be seen. | A light sheet kicks, waves and settles in 2 to 3 s. | Cloth hung from the rings. Cheap option: a material wave of 3 cm from the hit point, gone in 2 s. |
| P2-45 | 4 | MR/30_mirror_shot_004 to MR/31_mirror_after_029 | A few crumbs fly, then the mirror is whole apart from a small mark above the gun. | A star of cracks and falling pieces. | On a Glass hit swap to a cracked mesh and drop 5 to 8 pieces with physics. |
| P2-46 | 4 | MR/33_toilet_shot_000 to MR/34_toilet_after_002 | The toilet is shot and shows no break. Nothing chips off, and no water runs. | Lid or bowl shatters. | A broken variant with 6 to 10 loose pieces, then a wet patch on the floor. |
| P2-47 | 4 | MX/22_bed_into_004, MX/23_bed_push_000 to _055 | Pushing along the bed moves nothing: no slide, no dent in quilt or mattress. | The quilt drags at the thigh and the mattress dips. | Cloth on the hanging edge with a capsule on the officer's thigh. Let the bed move up to 4 cm on a spring. |
| P2-48 | 4 | RM/09_body_left_003, RM/11_body_feet_003, R/37_suspect_body_001, MX/08_lotman_hits_032 | Two drawstrings stick stiffly out of the chest, standing or lying. | They hang down, and fall to the side on a lying man. | A 4-bone chain for each cord, or lay them flat in the garment mesh. |
| P2-49 | 4 | MX/12_lotman_body_001, _002 | The hoodie does not sag. On a lying man the hem stands up as a rigid ring. | Cloth falls flat against belly and floor. | Cloth on hem and sleeves with 8 cm of free range, or a dead-pose morph that closes the hem. |
| P2-50 | 4 | RM/30_crouch_006 to _018, RM/32_stand_002 to _015 | Crouching and standing up both take about 0.4 s and look like one move played backwards. | Down in about 0.6 s. Up in 0.8 to 1.2 s with a forward lean. | Split `CrouchBlendSpeed` 9 into 6 down and 3.5 up. Pitch forward 6 degrees during the rise. |
| P2-51 | 4 | RS/74_crouch_walk_000, _030 | Crouched, the right knee shows a patch of bare skin through the trousers. | Cloth over the knee. | Hide the skin of the legs under the uniform. |
| P2-52 | 4 | RM/11_body_feet_003 | A man killed by a head shot has no wound on the face or in the hair. | An entry hole and blood through the hair. | `LFSuspectWounds.cpp` writes wounds to the garments only. Add the same wound inputs to the face material. |
| P2-53 | 3 | RM/21_walk | Walking roll is half that of real walks (table above). | The body sways over each foot and the horizon rocks. | `ExternalChestRollFollow` 0.45 to 0.9. Do not add random roll. |
| P2-54 | 3 | RM/21_walk | Left-right swing is half that of real walks, though part of the real figure is steering. | Shoulders turn with each step. | `ExternalChestYawFollow` 0.65 to 0.9, then measure again. |
| P2-55 | 3 | RM/19_jump_000 to _002; log | Full take-off speed on the first frame, with no knee bend. | 0.2 to 0.3 s of crouch before leaving the ground. | Delay `Jump()` by 0.18 s in `Input_JumpStart`, with a 10 cm dip. |
| P2-56 | 3 | RM/19_jump_004 to _014 | Near the top of the jump the view barely turns: 1 to 4 pixels a frame. | Gear lifts, arms rise, the chest rolls. | Add 2 to 3 degrees of slow roll and pitch in the air, and bounce of the gear on landing. |
| P2-57 | 3 | RM/28_spin; log | A 180 deg/s turn starts at full speed within one frame, like a tripod head. | Hips lag, and the chest overshoots 2 to 4 degrees and settles. | Feed changes of yaw speed into `LookSpring.Velocity.Y`, about 0.04 degrees per deg/s. |
| P2-58 | 3 | RX/29_aim_sweep_000 to _030 | Sweeping across 70 degrees, arms and gun keep their place in the picture like a sticker. | The heavy gun lags at the start and runs past the stop by 1 to 2 degrees. | In `UpdateHandgunPose` add 0.06 s of lag and 1.5 degrees of overshoot from yaw speed. |
| P2-59 | 3 | RX/28_aim_turn_006 to _009 | Arms and gun go from out of view to a full aim in 3 frames. | 0.2 to 0.3 s of visible travel from low ready. | `AimRaiseSeconds` is 0.35, but most of it happens below the picture. Start the raise higher, with the gun at the lower edge. |
| P2-60 | 3 | RM/33_lean_r_006 to _030 | A lean is a smooth camera tilt of about 18 degrees that eases to a stop. Nothing settles while it is held. | Weight goes onto one foot, with a small sway. | Keep the angle. Replace the plain ease with a spring (5 % overshoot) and add 0.5 degree of sway while held. |
| P2-61 | 3 | RS/80_wall_bump_024 to _045, RS/81_wall_slide_000 to _035; log | At a wall the lens ends about 15 cm from the blocks, and sliding along it costs no speed: 115 cm/s. | Belly and vest keep the lens 25 to 35 cm off, and the shoulder drags. | `CameraWallClearanceCm` 10 to 22. While a side contact holds, cap speed at 70 cm/s. |
| P2-62 | 3 | MS/39_jump_004 to _024; log | Under the walkway the jump is cut off at +90 cm instead of +127. He seems to hit the slab above, and the picture shows no knock. | Head strike and a sharp jolt downwards. | On an upward blocking hit call `AddLandingImpact` with the lost speed. |
| P2-63 | 3 | RS/84_feet_walk_030 to _040 | The planted boot moves about 35 pixels more than the floor under it over 10 frames. Allowing for height, the slip is about 5 cm (low confidence). | A planted boot does not move. | Lock the foot from heel strike to toe-off in the officer's foot placement. |
| P2-64 | 3 | RM/21_walk; log | He walks at 125 cm/s. The C++ default is 115, which the stride rate was tuned to. | Speed, step rate and step length agree. | The Blueprint sets its own speed. Feed 115 into it, or retune the steps. Check `DA_Bodycam` first. |
| P2-65 | 3 | RM/23_strafe, RM/24_back; log | Sideways 115 cm/s and backwards 100 are nearly as fast as forwards. | Careful side and back steps are about 60 to 80 cm/s. | Cap strafe at 85 and backward at 70 cm/s in the officer Blueprint. |
| P2-66 | 3 | RM/26_sprint; log | Sprint reaches 600 cm/s. The C++ default is 450. | 600 in boots, vest and belt is a very fit runner, and not for long. | Cap at 480 to 520 and fade to 400 after 5 s. |
| P2-67 | 3 | MX/05_lotman_idle_000 to _075 | For 2.5 s the standing man keeps one pose and one face. | He looks at the light, then away, and shifts a foot. | `LFSuspectMind.cpp`: the weight shift every 3.5 to 9 s is too small to see. Move the hip 3 to 5 cm, and take a real step every 8 to 15 s. |
| P2-68 | 3 | RM/11_body_feet_003, RM/09_body_left_003 | The blood pool is a flat dark blob with a hard edge behind the head. | It shines, has a thin edge, and runs along slope and joints. | `LFSuspectWounds.cpp`, `Tick`: one plain oval that starts after 2.6 s. Start at 0.8 s, grow from 3 drops into one, and use roughness 0.1. |
| P2-69 | 3 | RM/16_body_push_036, RM/17_body_moved; code | The pool belongs to the spot where he first lay. Move him and no smear or new blood follows. | A drag trail. | In `Tick`, when the wound is over 15 cm from the pool, lay a smear every 6 cm and start a new pool. |
| P2-70 | 3 | MX/11_lotman_walk_000, MX/12_lotman_body_000 | Blood does not agree with itself. First the whole hood is red-brown with torn white edges, then the front looks clean. | One stain grows from the hole, down with gravity. | Wounds may be placed in body space after the pose has changed **(guess)**. Store them in the garment's rest pose. |
| P2-71 | 3 | MX/08_lotman_hits_002 to _024 | The wound dot appears at full size in one frame, then turns pale pink. | A dark hole at once, with blood spreading for seconds and getting darker. | `Spread()` from 0.4 to 4 cm over 8 s. Multiply the cloth colour instead of blending to pink. |
| P2-72 | 3 | RM/08_body_top_002, RM/10_body_right_003 | The dead man's shoes hover above the floor with a gap in the shadow. | The heel edge rests on the floor and the foot falls outwards. | The physics foot may not cover the shoe **(guess)**. Grow the foot body by 2 cm at the sole. |
| P2-73 | 3 | MX/05_lotman_idle_000, R/33_suspect_shoot_000, RM/11_body_feet_003 | The skin under the collar is a flat, square-cut piece that does not follow the neck. | The neck runs on under the collar in every pose. | `PoseFace` in `LFTestSuspect.cpp` shrinks the chest bones to 0.8. Mask the skin under the hoodie and keep the scale at 1. |
| P2-74 | 3 | MX/08_lotman_hits_009 to _017 | When his head tips forward, the edge of the beard floats off the jaw as its own fringe. | Beard moves with the skin. | Check the beard's binding in `AddHair`. It may not match the face mesh in use **(guess)**. |
| P2-75 | 3 | RM/04_head_shot_002 to _006 | In the fast drop the hair breaks up into speckle. | Hair stays solid. | Thin strands fail in fast motion **(guess)**. Use hair cards while the head moves over 200 cm/s. |
| P2-76 | 3 | MS/41_bump_car_walk_030 to _060; log | Walking into a car: 125 to 0 cm/s, and the car does not rock. He then creeps sideways at about 2 cm/s. | The panel flexes and the car dips 1 to 2 cm. | 0.4 degree of damped rock on hits over 80 cm/s. Full stop when the push is within 10 degrees of head-on. |
| P2-77 | 3 | RM/47_shelf_bump_020 to _044; log | Hitting the bench at walking speed is a dead stop in one frame. | Hips stop and the chest tips over the edge 5 to 10 degrees. | On a blocking hit below 110 cm, pitch forward 6 degrees and come back in 0.5 s. |
| P2-78 | 3 | Code, `LFMotelAmbience.cpp` `TickDoors` | The door swing is a fixed 0.5 s curve to 80 degrees. No bounce, no closing, and it passes through the officer while it moves. | Speed depends on the push, the knob hits the wall, the door drifts back. | A hinged physics door: 25 kg, damping 1.5, limit 88 degrees, restitution 0.15. |
| P2-79 | 3 | ME/58_door_push_024 to _088 | An officer walks into the room and the man inside does not start or turn. | He jumps and turns his head at once. | `Startle()` in `LFSuspectMind.h:48` exists, but nothing calls it. Call it on door opening, first light in the face, and footsteps under 3 m. |
| P2-80 | 3 | ME/64_room_lamp, MR/17_pillow_shot; code | Lamp, TV and phone cannot be knocked over. | They tip, and the lamp throws its light across the room. | Do the lamp first: simulate it, 1.5 kg, with the light attached. |
| P2-81 | 2 | Code, `DropOldMagazine` in `LFBodycamCharacter.cpp` | The dropped magazine ignores the officer, so boots pass through it. | It is kicked away or rolls under the sole. | Let the foot spheres from P2-35 push it. |
| P2-82 | 2 | MS/43_rail_push, MS/44_rail_jump; log | Pushed against the rail he slides 14 cm sideways off the post. In the jump he is set back 15 cm. | He leans on the rail and stays. | Give post and rail one simple shared collision box. |
| P2-83 | 2 | RM/30_crouch; log | Crouched, his collision is only 96 cm high. He holds that for seconds with no strain in the picture. | A low squat starts to shake, or one knee goes down. | Crouched half height 48 to 58. Raise the sway by 50 % after 4 s. |
| P2-84 | 2 | Code, `LFTestSuspect.cpp:338` | Every dead face ends with the same half-shut lids. | Lids, jaw and gaze differ from body to body. | The value is fixed at 0.42. Pick 0.15 to 0.7 for each eye, and open the jaw 5 to 15 degrees. |
| P2-85 | 2 | RM/05_head_fall; code | After a killing the standing view is as calm as before (0.6 to 0.9 deg/s). | Faster, deeper chest motion for a minute. | `UpdateIdleSway`: `ShotStress` fades with a 4 s time constant. Use 25 s, and add 0.3 exertion per jump or wall hit. |

## Ten fixes with the most score per hour

1. **An upright capsule on the living suspect, and a lens sweep that sees people** (P2-01, P2-02). Removes the worst picture in the game.
2. **Jump height, sprint cap, stair speed, side and back speed** (P2-09, P2-12, P2-65, P2-66). Mostly numbers, but set them where the officer Blueprint sets its own.
3. **Less joint brake in the fall** (P2-04, P2-05, P2-21, P2-22). A few values and the fade time.
4. **Make the body rest** (P2-14, P2-16 to P2-19). More damping after 1.2 s, a loose neck, no sleep before the heavy parts touch.
5. **Sprint camera at twice its present swing, with a heel-strike shake** (P2-26, P2-27, P2-53). Settings plus one small spring.
6. **Landing, wall and bench impacts in the camera** (P2-28, P2-29, P2-62, P2-77). One impact function with a vertical spring.
7. **Foot spheres on the officer** (P2-07, P2-35, P2-41, P2-42, P2-81). One component helps bodies, cases and the magazine.
8. **Twenty loose props in room 205 and the booth** (P2-10, P2-80). A script change, then mass and sleep checks.
9. **Targets, lane sign and curtain that move when touched or hit** (P2-33, P2-34, P2-44). A pivot tilt and a material wave are enough.
10. **Stagger steps and a second-hit collapse** (P2-03, P2-24, P2-25). The longest job here, and the one that most changes how a shooting looks.

## What could not be checked

- **The door swing itself.** In both clips the door was open before the first frame. P2-78 comes from code only.
- **Crouch walking.** In both clips the officer was stuck against a post or a wall.
- **Lamp and TV when hit.** The shots went into the wallpaper.
- **The lot man's fall.** The arms hide it or he is out of view (MX/09_lotman_fall). His result comes from the log and the next clips.
- **A clean sprint stop.** The booth post ended part of it.
- **Puddles underfoot.** Feet are out of view in MX/14_puddle_walk. No code for a footstep in a puddle was found.
- **Feet while turning on the spot, and a real vault.** No clip shows either.
- **Blinking and gaze over a long time.** The idle clips are 3 to 4 s long.
- **Stutter in play and network play.** Captures run in slow time at a fixed step.
- **Values stored in Blueprints and `DA_Bodycam`.** They need the editor. Check the stored value before changing a default in `LFBodycamSettings.h`.
