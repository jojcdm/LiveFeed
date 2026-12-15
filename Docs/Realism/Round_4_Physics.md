# Round 4: bodies and physics

Judged only from the frames and capture logs in `Saved/Playtest/Realism_R4`. Frame names leave off `.png`.
Prefixes: `RW/` range_wounds, `RL/` range_limp, `RM/` range_move, `MR/` motel_room, `RS/` range_shoot, `MS/` motel_shoot, `R/` range, `M/` motel (each `<route>/frames/`).
Frames are 1/30 s apart. Officer speed and height come from the log (body position, not camera). Camera sway was measured by frame-to-frame image shift. Fixes are likely causes and starting points: no code was read and nothing was run.

## Score: 32 / 100

| Area | Score | Why |
|---|---|---|
| Suspect's look | 45 | Face and one-tone hoodie hold up at 2 to 3 m. Hair turns to silver static at range and dissolves into a speckled mosaic when he moves. Edges of sleeves and jeans are serrated. |
| Idle and reactions | 33 | Shielding the eyes and hands up read well. After a hit he freezes in one pose for 3 to 5 s. |
| Hit reactions by place | 33 | Head shot, first leg hit and chest hit are good. A belly hit straightens a kneeling man up, and dead bodies roll a quarter turn under pistol rounds. |
| Falls and rest | 45 | Down in 0.3 to 0.8 s and still in 1.6 to 3.5 s, poses mostly natural. The head sinks into the dresser twice, one body is a tight ball. |
| Wounds and blood | 22 | Blood in the air reads as hair, scratches or dirt. Red spikes stand out of wounds, specks hang in the air, floor drops vanish, cloth stains are pink paint. |
| Officer's movement and camera | 33 | Sprint and wall knock are fair. Standing, the camera is a tripod: zero movement. Jump does nothing on flat ground and is a 1 m leap near a shelf. Crouch walk is tilted and faster than walking. |
| Loose things and collisions | 18 | The officer walks through a corpse. The lens ends flat on a target, a car hatch and a post; nothing he touches moves. |

The plain average is 32.7. Nothing is taken off or added: the two worst faults (walking through the body, blood that does not read as blood) are already in the moments every player watches.

## What already works (keep it)

- Head shot: a dark entry mark on the forehead, he drops straight down within about 0.3 s, ends face-down with bent legs and a dark pool forming under the head, at rest in 1.6 s (`RM/06_head_shot_001` to `_010`, `RM/11_body_left_003`, `RM/12_body_right_003`, `RM/14_body_face_002`).
- First leg hit at close range: the knee gives, the hand goes to the thigh, he shuffles back and lowers to one knee about 1.3 s later (`RL/04_leg_003` to `_030`, `RL/08_limp_000` to `_044`).
- Upper chest hit: hands come in to the chest, he hunches and stays on his feet (`MR/09_sus_one_006` to `_030`, `MS/52_sus_one_006` to `_030`).
- Light in the eyes and hands up before the shot (`MR/09_sus_one_000`, `MS/52_sus_one_000`).
- Settling: logged rest after 1.6 to 3.5 s with at most 4.6 cm of rise, against up to 7 s and 21 cm in round 3.
- Sprint: strong bob and roll, stop from 5.4 m/s in about 0.5 s (`RM/30_sprint_030` to `_060`, motel_shoot log step 39).
- Running into a wall now gives a knock, blur and drift of the picture (`RM/47_wall_sprint_044` to `_060`).
- Hoodie is one cloth and one tone with a real hood (`RW/05_leg_000`, `RM/20_body_push_020`).

## Findings

| ID | Sev | What is wrong | Evidence | Real thing | Likely fix |
|---|---|---|---|---|---|
| P4-01 | 5 | The officer walks through the dead man. His trouser legs pass into the torso for over a second, the body does not move a finger's width and nothing is felt in the picture. | `RM/20_body_push_028` to `_060` | A boot that meets a body stops, shoves it, or steps up and over with a stumble. | Give the officer's legs a capsule that collides with the ragdoll (with a force cap), or block the walk and step over. Never let the officer capsule ignore the corpse. |
| P4-02 | 5 | Blood in the air does not read as blood. On a body hit it is a fan of thin, straight, dark-brown bristles rising like a broom head with grey haze, for 0.3 s. On a leg hit it is a few one-pixel dark arcs that look like scratches on the lens. Not red, not stringy, not shaded, and far too little for the owner's brief. | `RW/14_kill_003` to `_013`, `RW/18_deadhit_004` to `_020`, `RL/04_leg_003` to `_009` | A burst of dark-red liquid: thick ropes and sheets near the wound that neck into beads within a few frames, glossy highlight on each, falling on arcs; mist behind it. | Rebuild the strands as lit liquid (red albedo, wet spec, thickness varying along the strand, beads at the tips), several per hit, on ballistic paths. Drop the grey haze. Scale the amount up. |
| P4-03 | 4 | Standing, the chest camera is locked solid: zero pixels of movement over 151 frames, and nearly none in two other standing shots. It looks like a tripod. | `RL/10_limp2_000` to `_150`; `RS/04_gun_idle_012` to `_060`; `RS/46_sus_idle_000` to `_090` | Breathing and balance shifts always move a chest camera, a few pixels a second even at rest. | Add a breathing and sway layer at all times when standing, larger with a gun up and after exertion. |
| P4-04 | 4 | A dead body spins under pistol rounds. Four hits lift a shoulder and turn him about a quarter turn onto his back with an arm flung out in about 1 s. | `RW/14_kill_000` to `_030` | A pistol round into a body on the floor gives a small jolt; limbs barely move. | Cap the impulse on dead bodies to a twitch and raise damping once the body is at rest. |
| P4-05 | 4 | A hit lifts him. Kneeling and hunched, a belly hit straightens his trunk upright, the head rising clearly against the background. | `RW/09_belly_hold_001`, `RW/10_gut_000`, `_013` to `_030` | Shot in the belly while down, he curls further and folds. | Start every reaction from the current pose and only allow it to go lower. |
| P4-06 | 4 | Red spikes stand out of wounds: a crown of stiff red points 3 to 5 cm tall on the back of the dead man, and red twigs sticking out of the face. Red specks hang still in the air above a body for over 2 s. | `RM/18_body_shot_060`, `RM/20_body_push_028` to `_044`; `RW/18_deadhit_060`; `RW/15_down_000` and `_060` | Blood on a still body only soaks and runs downward; nothing stays in the air. | Find the mesh or frozen particle used as a "splash" decal and remove it. Kill all air particles on contact or after 0.5 s. |
| P4-07 | 4 | Floor blood vanishes. A field of drops round the head-shot body is gone 2 s later from the same view, after three more hits. | `RM/18_body_shot_006` against `_060` | Blood on the floor stays. | Raise the decal cap or recycle the oldest far-away decals, never those in view. |
| P4-08 | 4 | Jump is broken both ways. On flat ground nothing happens (height constant, picture still after 8 frames). Near the shelf the officer leaps 106 cm, 0.6 s in the air, and the lens nearly hits the lane-4 sign. | `RM/23_jump`, `RM/24_jump2`, `MS/40_jump`, `MS/45_rail_jump` (log heights flat); `RM/52_shelf_jump_000` to `_020` (log 88 to 194 cm), `RM/52_shelf_jump_006` | In full duty kit: a dip, 20 to 30 cm of lift, hard landing. | One jump: wind-up, 20 to 30 cm, landing dip. Check what boosts it near the shelf (a mantle or step-up firing). |
| P4-09 | 4 | Walking into things ends with the lens on them. On a target he stops with the lens flat against the paper for 1.5 s and the stand does not even sway. Same on the car's hatch (the car does not rock) and a walkway post. | `RM/49_target_bump_045` to `_075`; `MS/42_bump_car_walk_033` to `_060`; `MS/44_rail_push_005` to `_015`; `RM/47_wall_sprint_046` to `_060` | A chest camera stops 20 to 30 cm out, the body bumps and rebounds, a light target stand rocks or tips. | Larger collision radius for the camera, knock-back by speed, simulate light props (stands, targets). |
| P4-10 | 4 | Hair breaks into salt-and-pepper static at 3 to 7 m, turns silver-white under light, and while he crouches and falls the whole head dissolves into a speckled mosaic. | `RL/08_limp_000` to `_060`, `RW/06_limp_040`, `RS/46_sus_idle_000`; `R/33_suspect_shoot_012` to `_026`; checker pattern on forehead `RW/18_deadhit_060` | Dark hair reads as a soft dark mass with a thin sheen. | Dithered hair cards under TAA: use a proper hair shading mode or more coverage, lower spec, fix the dither pattern with temporal settings. |
| P4-11 | 4 | Cloth stain is pink paint: washed-out pink blotches with white mottling on the dead man's top, glowing under the light. | `MR/19_sus_look_002` | Blood on dark cloth soaks dark, nearly black-red, matt, with a wet sheen only at the centre. | Darken and saturate the stain colour, multiply rather than overlay it, lower its brightness under direct light. |
| P4-12 | 4 | The head sinks into the dresser. Top of the skull disappears into the base; only the lower face shows. Seen in both motel runs. | `MR/19_sus_look_002`, `MS/58_sus_look_002` | Head stops against the furniture, neck bent, or rolls away. | Check the ragdoll head collision against the dresser and pushout limits. |
| P4-13 | 3 | Frozen after hits. On one knee he stays 5 s with a hand hovering over the floor. Hit three times, he holds a kneeling lunge for 3 s. Standing he is a statue with arms straight down. | `RL/10_limp2_000` to `_150`; `RS/46_sus_idle_000` to `_090`; `MS/49_sus_watch_000` to `_060` | Rocking, breathing hard, clutching the wound, shifting weight, looking around. | Layer breath, wound-hold and weight-shift on hurt idles, every 1 to 3 s. |
| P4-14 | 3 | Blood from a leg hit lands 1 to 2 m toward the shooter, as a trail under the officer's feet, while the exit wound faced away. | `RW/05_leg_010` to `_040`, `RW/06_limp_100`, `RL/14_over_002` | Most blood falls at his feet and behind him; back-spatter is fine mist that goes less than a metre. | Throw floor drops along the exit direction and straight down; cap back-spatter range. |
| P4-15 | 3 | Floor drops are a paint field: bright cherry-red, evenly sized round dots spread over about 3 m round the body. On the motel carpet they sit on top like stickers. | `RM/10_body_top_002`, `RM/11_body_left_003`; `MR/19_sus_look_002` | Drops close to the body and the wound, mixed sizes, darker; on carpet they soak in and lose edges. | Fewer, more varied drops near the body; carpet material should blur and darken decals. |
| P4-16 | 3 | Crouch walk tilts the picture about 8 to 10 degrees and holds it for 1.5 s. Crouch walk is faster than walking (1.33 against 1.28 m/s). | `RM/35_crouch_walk_016` to `_060`; range_move log steps 25 and 35 | Roll swings around level each step; crouch walk is about half walking speed. | Centre the roll on zero; cut crouch speed to 0.6 to 0.7 m/s. |
| P4-17 | 3 | One body ends as a tight ball, knees tucked, folded like kneeling in prayer, a 60 cm lump. | `R/34_suspect_down_075`, `R/36_suspect_approach_006`, `R/37_suspect_body_000` | Legs slide out, trunk lies flat or on its side. | Lower joint stiffness at death so knees and hips straighten under weight. |
| P4-18 | 3 | Backing away after the leg hit he is bent nearly double, hands by his knees, and covers about 3 m in 5 s like that. | `RW/06_limp_000` to `_210` | Upright or half upright, hopping on the good leg or holding on to something. | Use a hurt walk with a more upright trunk; limit the distance. |
| P4-19 | 3 | Back wound stain on the hoodie is a hard-edged red block. | `RM/18_body_shot_060`, `RM/20_body_push_020` | Soft, uneven stain spreading by the weave from a small hole. | Soften the mask edge, add a hole. |
| P4-20 | 3 | The officer's sleeves are puffy, quilted, duvet-like, and in rooms they are a black blob over a third of the picture. | `RW/06_limp_100`, `MR/09_sus_one_000`, `MS/52_sus_one_000` | A uniform shirt or thin jacket sleeve, visible creases and colour even in shade. | Thinner sleeve mesh, real uniform fabric; let auto-exposure or a fill keep some detail. |
| P4-21 | 2 | Hand goes to the belt, about 20 cm above a hit at 67 cm. | `RW/05_leg_004` to `_008` | Hand presses the wound. | Aim the reach at the bone nearest the hit. |
| P4-22 | 2 | Sleeve and jeans outlines are serrated with dark teeth during motion. | `RL/04_leg_001` to `_004` | Clean or softly blurred edges. | Motion vectors on the body and lower sharpening (persists from P3-24). |
| P4-23 | 2 | Nothing loose reacts: no brass moves when walked through, the sprint brushes a target stand that does not sway. Contact is likely but not proven. | `RM/54_brass_kick_000` to `_060`, `RM/30_sprint_056` to `_062` | Brass skitters, a stand wobbles. | Physics on brass and stands, small sweep at the feet. |
| P4-24 | 2 | A grey fuzzy clump lies at the dead man's elbow. | `MR/19_sus_look_002` | Nothing there. | Likely a detached hair or beard card. |

Count: severity 5: 2, severity 4: 10, severity 3: 8, severity 2: 4.

## Measurements

| What | Value | Source |
|---|---|---|
| Walk / strafe / back / crouch walk / sprint | 1.28 / 0.94 / 0.78 / 1.33 / 5.56 m/s | range_move log |
| Crouch height drop | 40 cm | range_move log, step 34 |
| Shelf jump | 106 cm up, 0.67 s in the air; flat jump 0 cm | range_move log, steps 23, 52 |
| Car bump stop | 1.28 m/s to 0.02 in 0.1 s | motel_shoot log, step 42 |
| Standing camera sway | 0 px over 151 frames | image shift, `RL/10_limp2` |
| Down / at rest | 0.37 / 2.4 s (RW), 0.40 / 1.6 (RM), 0.83 / 3.5 (MR), 0.77 / 1.7 (MS); rose 0.3 to 4.6 cm | logs |

## Not judged

- **Slow sinking after the belly hit (RW step 11).** The held gun covers him the whole time.
- **The range_limp kill and second leg hit.** The second round hit the floor and all five "kill" rounds went 20 m downrange into the trap plate; he was kneeling below the aim point.
- **Head shot in range_wounds after revive.** The round hit the floor.
- **Range_shoot suspect hits.** He was struck by rounds during the dark-room steps, and the capture ends in step 55.
- **Falls in the motel rooms.** Hidden behind the officer's arms; only the end state was seen.
- **White cloud at the suspect in rooms.** Looks like muzzle smoke in front of him; left to the weapons review.
- **Stairs, swinging door, sound.**
