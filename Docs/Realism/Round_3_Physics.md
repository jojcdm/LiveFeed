# Round 3: bodies and physics

Judged only from the frames and capture logs in `Saved/Playtest/Realism_R3`. Frame names leave off `.png`.
Prefixes: `RM/` range_move, `RL/` range_limp, `MR/` motel_room, `RS/` range_shoot, `MS/` motel_shoot, `PW/` precheck/range_wounds (each `<route>/frames/`).
Frames are 1/30 s apart. Officer speed and height come from the log. Heights are the body position, not the camera. Fixes are likely causes and starting points: no code was read and nothing was run.

## Score: 35 / 100

| Area | Score | Why |
|---|---|---|
| Suspect's look | 45 | The face holds up at 2 m in soft light. The cut-out collar, the spikes at the neck and the two-tone top do not. |
| Idle and reactions | 38 | Shielding his eyes and raising his hands read well. After that he is a statue with planted feet. |
| Hit reactions by place | 30 | The first leg hit and the chest hit are good. Any later hit can make him jump up or throw an arm at nothing. |
| Falls and rest | 32 | The drop itself is quick and heavy. The dead then hold a limb in the air, keep moving or rise again. |
| Wounds and blood | 35 | Floor drops and cloth stains are fair. Blood in the air looks like red yarn and twigs. |
| Officer's movement and camera | 48 | Walk and sprint sway are in the range of the police clips. Jump, wall contact and crouch walk are not. |
| Loose things and collisions | 28 | Running into a wall has no impact, and no contact with the body is seen. Little else was captured. |

The plain average is 36.6. One point is taken off because the worst faults sit in the moments every player watches: the second hit and the body on the floor.

## What already works (keep it)

- First leg hit: the leg buckles, he is on one knee about 0.65 s after the hit and both hands go to the legs (`RL/04_leg_002` to `_022`).
- Upper chest hit: hands come down and in to the chest in about 0.5 s, he stands hurt for about 3.4 s, then sinks to a knee (`RM/04_head_shot_002` to `RM/05_head_fall_060`).
- Light in the eyes: a hand goes up over the face (`RM/02_aim_004`).
- Stain on the trouser leg grows between `RL/08_limp_000` and `_080`.

## Findings

| ID | Sev | What is wrong | Evidence | Real thing | Likely fix |
|---|---|---|---|---|---|
| P3-01 | 5 | A hit lifts him. On one knee, shot in the other leg, he springs to his feet in about 0.3 s, drops back, then stands up on two shot legs about 1.5 s later. In the motel he goes from kneeling to standing while four more rounds land. | `RL/06_leg2_003` to `_011`, `_022`, `_046` to `_066`; `MR/11_sus_more_002` to `_060` | A second leg hit takes away the last support: he goes down to hip or hands and stays there. | Start every hit reaction from the current pose, never from the standing one. Let posture only go down after a leg hit. Two leg hits, or three hits in all, should mean no standing. |
| P3-02 | 5 | The dead hold limbs in the air. On his back, one bent arm stays raised with nothing under it for over 5 s, knees up, stiff as a toppled statue. | `RS/58_sus_hits_076`, `RS/59_sus_fall_010` to `_120`, `RS/61_sus_walkup_048` | Every limb drops to the floor within about half a second. | Fade joint drives and any pose matching to zero within 0.3 s of death. Do not let the body sleep while a hand or forearm is off the floor. |
| P3-03 | 5 | Blood in the air is red yarn: thin, even, curled cords with sharp kinks, in a tangle beside him. One dark cord stands upright over the body for at least 0.2 s. The amount is not the complaint. | `RL/12_kill_005`, `_017`, `_020`, `_023`, cord in `_038` to `_044` | A stretched sheet breaks in a few hundredths of a second into beads and short threads, thick at the head, thin at the tail, all on smooth arcs. | Give strands uneven width, pinch them into drops after 2 to 4 frames, and carry every point on its own ballistic path so the thread stays smooth. Remove any strand older than 0.15 s. |
| P3-04 | 4 | Arms swing to places that mean nothing and lock there. After the second leg hit the left arm crosses the body and points past the right hip, hand open, for over 11 s. In the motel, shot in the forearm, he slowly lifts the other arm straight up the wall and holds it. | `RL/06_leg2_003` to `RL/11_chest_002`; `MR/09_sus_react_000` to `_045`, `MR/10_sus_on2_000` | The hand goes to the wound and presses, or goes out to take weight. | Aim the hand at the wound's current bone position, and cancel the reach if it is out of range or the elbow would cross the chest. Test the wall brace: the hand target looks far too high. |
| P3-05 | 4 | There is no limp. In 9 s of the two limp steps both feet stay on the same spot. He does not shift weight, hop or back away, with the gun about 2 m off. | `RL/08_limp_000` to `_120`, `RL/10_limp2_000` to `_150` | Weight goes to the good leg, the hurt foot barely touches, short uneven steps, a search for support. | Play a real limping walk with foot locking. Until then shift the hips 5 to 8 cm over the good leg and lift the hurt heel. Check why the back-away does not start. |
| P3-06 | 4 | Cut-out collar: a hard-edged, four-sided hole shows bare skin under the neck, in every view, standing or dead. | `RL/10_limp2_060`, `RL/03_legaim_003`, `RM/16_body_push_048` | A round neck or a hood opening with a ribbed edge and some thickness. | Looks like a wrong hide mask or a missing inner garment. Fix the mask or add an undershirt. |
| P3-07 | 4 | Two stiff black spikes stand out of the neck. They point into the air when he bows and when he lies dead. | `RL/10_limp2_060`, `RM/16_body_push_048`, `RM/12_body_face_002` | Hood strings hang and lie on the chest, or are not there. | Probably hood strings or stray hair cards with no physics. Remove them or simulate them with collision. |
| P3-08 | 4 | The body moves after death. In the motel the head lifts and sinks again for 4 s while the trunk lies still. The log gives 7.0 s to rest with the head 31 cm up. Three of six logged falls also rise about 21 cm on the way down, and one body is sitting nearly upright in a still. | `MS/55_sus_fall_000` to `_120`; `RM/09_body_left_003`; "rose 21.4 / 21.1 / 21.2 cm" in range_move, range_shoot, motel_shoot logs | Down, one small settle, still within about a second. | Find what pushes the head: likely overlap with the dresser or a fading drive. Cap the speed at which overlaps are pushed out, and raise damping after first contact. |
| P3-09 | 4 | The entry burst is a flat red star with twig-like arms, the same kind of shape on chest, belly and shin. | `RM/04_head_shot_002`, `_003`; `MS/51_sus_one_002`; `RL/04_leg_006` | A small dark spot and a faint short mist at the entry. More goes out of the back. | Replace the star with 3 to 5 varied mist pictures lasting 2 to 3 frames. Keep the strings for the exit side. |
| P3-10 | 4 | The weapon light burns the face to white paper with ink-black hair, at 3 to 4 m. All features go. | `RM/04_head_shot_000` to `_007`, `RM/03_head_on_017`, `MS/51_sus_one_008` | Bright, but with soft roll-off; skin keeps colour and shape, and the camera darkens the picture. | Meter the face into exposure, soften the highlight shoulder on skin, and lower skin shine and beam centre strength. |
| P3-11 | 3 | No contact between officer and body is ever seen. He walks 2 s close by it, his leg passing over the dead man's foot and hand in the picture, and neither moves a finger's width. He may just clear them, so this is a likely fault, not a proven one. | `RM/16_body_push_024` to `_048` | A boot that touches shoves the hand or foot aside, or he visibly steps over it. | Test a walk straight across the trunk. If nothing moves, give the feet and shins small moving colliders that wake the body, with a force cap so it does not fly. |
| P3-12 | 4 | Running into a wall is a camera slide. 5.6 m/s goes to zero in 2 to 3 frames, then the lens sits against the blocks. No bounce, no arms, no grunt of the picture. | `RM/43_wall_sprint_040` to `_070`, log of the same step | Hands come up, shoulder hits, chest and camera kick back 10 to 20 cm. | Stop the lens at least 25 cm out, add a knock-back and roll by impact speed, and raise the forearms. |
| P3-13 | 3 | Nerves only, no person: hands stay at one height with the same arms, feet never move. | `RS/46_sus_idle_000` to `_090`, `PW/11_sink_020` to `_240` | Arms sink and come up again, weight shifts, he looks at the gun, the door, his hands. | Layer small random arm sag, head turns and a foot shift every 3 to 8 s. |
| P3-14 | 3 | The top is two garments: trunk clearly darker than the sleeves, with a hard line at the shoulder. | `RL/04_leg_000`, `RM/02_aim_004`, `MS/54_sus_more_060` | One cloth, one tone. | Match base colour and roughness of the two parts and check for a double-dark contact shadow on the trunk. |
| P3-15 | 3 | Cloth has no life: no pull at the hit, no folds at the waist when he kneels, no hang when he lies. | `RL/04_leg_026`, `RL/16_end_003`, `RM/16_body_push_044` | Fabric bunches at hip and elbow and sags to the floor. | Add cloth physics on the hem or pose-driven wrinkle maps. |
| P3-16 | 3 | Pools have a hard, scalloped edge and one flat near-black tone. They start beside the body, not from under the wound. | `RM/16_body_push_048`, `RL/14_over_002` | Smooth rounded edge, thin red rim, running along slope and joints from under the body. | Grow the pool from the wound's floor point with a smooth mask, thickness-based colour and wet shine. |
| P3-17 | 3 | White sparkle where body, pool and light meet. It flickers like snow at the shoulder. | `RM/16_body_push_036`, `_044`, `_048` | A clean wet highlight. | Likely shiny pool noise or a shadow error. Raise minimum roughness and lower normal strength on the pool. |
| P3-18 | 3 | The chest wound is a glossy red smear, not a hole with a stain round it. | `RM/16_body_push_036` to `_048` | Small dark hole in the cloth, dull stain spreading by the weave. | Separate hole and stain masks. Make the stain darker and matt, shiny only at its centre. |
| P3-19 | 3 | Floor drops are long darts in a fan at the officer's feet, most the same shape. | `RL/14_over_002`, `PW/16_aimbody_002` | Near the body round drops, longer only far out, very mixed sizes. | Stretch each drop by its landing angle and use more shapes and a wide size range. |
| P3-20 | 3 | Jump is pure lift. 40 cm up, 0.57 s in the air, already 9 cm up one frame after the start, in full kit. The two jumps roll the same way by a similar amount. | `RM/19_jump_000` to `_024`, `RM/20_jump2_003` to `_018`, log of the same step | Dip of about 0.2 s, 20 to 30 cm of lift with gear, a hard landing with knees giving. | Add a wind-up before lift-off, cut the height, add a landing dip, vary the roll. |
| P3-21 | 3 | Crouch walk tips the picture about 9 degrees and it stays tipped for more than a second. | `RM/31_crouch_walk_020` to `_060`, `RM/32_stand_000` | The tilt swings left and right with each step around level. | Centre the roll on zero and pull it back within half a step. |
| P3-22 | 2 | Standing with the gun up, the chest camera is stiller than most police windows: about 1 pixel of sway over 5 s, against 2 to 9 in the calmest clips. | `RL/10_limp2_000` to `_150` | Breathing and small balance shifts always show. | Double or triple the breathing and sway when standing. |
| P3-23 | 2 | Hair turns from black to silver as the head tilts under the light. | `MR/13_sus_walk_020` and `_035`; `RL/12_kill_008` to `_014` | Dark hair stays dark with a thin shine. | Lower hair shine and fix hair self-shadowing. |
| P3-24 | 2 | Hem and limbs break into jagged, dark-rimmed edges when he moves. | `RM/08_body_top_002`, `RM/07_body_walk_029` | Clean or softly blurred edge. | Check motion vectors of the body and lower sharpening on moving skin and cloth. |

Count: severity 5: 3, severity 4: 8, severity 3: 10, severity 2: 3.

## Measurements

| What | Value | Source |
|---|---|---|
| Walk / sprint / crouch walk / back | 1.28 / 5.56 / about 1.0 / 0.78 m/s | range_move log |
| Sprint build-up | full speed after about 0.75 s | range_move log, step 26 |
| Sprint stop | 0.5 s and 1.2 m | range_move log, step 27 |
| Walk sway of the picture | 1.7 Hz up and down, 1.0 Hz roll, inside the range of the police clips | picture tracking |
| Down and at rest after the final cause | 2.3 and 3.7 s (RM), 0.77 and 2.1 (RL), 1.13 and 4.4 (MR), 0.40 and 2.7 (RS), 0.90 and 7.0 (MS), 0.47 and 7.0 (PW) | logs |

The clip comparison is rough: 30 windows of 3 s in six clips, with unknown lens and unsorted activity.

## Not judged

- **Head hit.** The round of the "head shot" step landed 132 cm up, in the upper chest, so a true head hit was never shown.
- **Belly hit and slow sinking in precheck.** Both that round and the leg round hit the floor. The later "chest" rounds landed at 65 to 80 cm, hip and thigh. `MS/51_sus_one` shows one belly-height hit in the motel.
- **Rounds into a dead body.** All of them hit the floor beside it (RM step 14, PW step 17).
- **Walking away on a hurt leg.** Never happened, see P3-05.
- **Shelf, loose brass and target bump.** range_move ends in the middle of step 45, before contact with the target.
- **Stairs and a swinging door.** Only stills or an already open door in the steps looked at.
- **The end of the motel_room fall.** The body is hidden by the dresser and bed.
- **Sound.**
