# Realism 200: status of Jack's list

Jack's 200-item realism list (2026-12-09), checked against the code on branch `gasp` at d4bd643.

**Tags**
- **DONE**: in the game now.
- **PARTIAL**: some of it is there; the note says what's missing.
- **TODO**: not started.
- **CONFLICT**: clashes with the 2026-12-09 look target (near-zero blur, crushed blacks). The target wins: these become sliders, off by default.
- **NEEDS-ASSET**: can't be done without a file we don't have; the note says which.

**Effort**: S is up to half a day, M is one or two days, L is more than that.

Statuses come from reading the code and settings and from the captures in `Saved/`. They have not been rechecked one by one in play.

| # | Item | Status | Effort | Where / what's left |
|---|------|--------|--------|---------------------|
| **Optics** |||||
| 1 | Rolling-shutter skew on whips/recoil | TODO | M | No skew pass; needs per-row time offset in the footage material |
| 2 | Rolling-shutter muzzle-flash banding | DONE | – | `LFMuzzleFlashComponent::CaptureFrames`, band in `GetBand` |
| 3 | Luminance-dependent grain | DONE | – | `NoiseShadowCodes` / `NoiseMidCodes`, footage material |
| 4 | Low-light chroma noise | DONE | – | `ChromaNoise`, `NightNoiseBoost` |
| 5 | 4:2:0 chroma softening | DONE | – | `bChroma420` |
| 6 | H.264 macroblocking on fast motion/smoke | DONE | – | `Blocking`, `CompressionSmear`, `MotionStarve` |
| 7 | Over-sharpen halos | PARTIAL | S | `Sharpen` exists; no visible halo ring yet |
| 8 | Auto-exposure hunting | DONE | – | `AdaptDarkSpeed` / `AdaptBrightSpeed`, metering |
| 9 | Post-shot exposure dip, 0.3–0.5 s back | DONE | – | `ShotExposureDipEV` −0.35, `ShotExposureHoldSeconds` |
| 10 | AWB drift sodium ↔ fluorescent | PARTIAL | M | `WhiteBalance` is fixed; no drift with scene colour |
| 11 | Hard clip + magenta/cyan knee | PARTIAL | S | `HighlightClip`, `HighlightKnee`; no colour shift in the knee |
| 12 | Near-field blur < 30–40 cm | DONE | – | `NearBlurPx`, `NearBlurAtCm` |
| 13 | Barrel fisheye, soft corners | DONE | – | `BarrelK1/K2`, `CornerMaskStrength`, `EdgeSoftness` |
| 14 | Lateral CA in the outer 35% | DONE | – | `ChromaticAberration` |
| 15 | Grease smears on bright lights | DONE | – | `T_LensDirt`, `bDirtyLensStreaks` |
| 16 | Raindrops on the lens outdoors | TODO | M | Lens-water layer for the motel exterior |
| 17 | Condensation entering a warm room | TODO | M | Timed fog layer on the lens |
| 18 | 30 fps night motion blur | CONFLICT | S | `MotionBlur` setting exists; keep it 0 by default, slider only |
| 19 | Lifted black floor | CONFLICT | S | `BlackFloorCodes` exists; keep it 0 by default, slider only |
| 20 | Burnt-in timestamp | PARTIAL | S | Overlay done (`LFBodycamHUD`); no compression bleed round the text |
| **Body** |||||
| 21 | Chest-harness pendulum lag | PARTIAL | M | `AccelTiltDegrees`, look lag; no true pendulum on start/stop |
| 22 | Asymmetric L/R heel strike | DONE | – | `bUseMocapSteps`, `StepRandomness` |
| 23 | Foot-plant slope pitch on stairs/ramps | TODO | M | Needs the floor normal under each step |
| 24 | Sprint torso twist | DONE | – | `SprintTwistScale`, `ChestTwistFromMocap` |
| 25 | Post-sprint chest heave | TODO | S | Breathing amplitude after a sprint |
| 26 | Gear jostle on hard stops/landings | PARTIAL | S | `LandingKick`; nothing on hard stops |
| 27 | Crouch dip + forward pitch | PARTIAL | S | Crouch blend; no pitch-forward |
| 28 | Vault hand-plant dip/roll | PARTIAL | M | Vault exists (capture mode 9); no hand-plant jolt |
| 29 | Door push/shoulder jolt | TODO | S | |
| 30 | Lean roll + shift | DONE | – | `LeanDistanceCm`, `LeanRollDegrees` |
| 31 | Stair cadence | TODO | M | |
| 32 | Wet micro-slip on hard stops | TODO | M | |
| 33 | Vest/collar edge in view looking down | TODO | M | Needs a vest mesh |
| 34 | Boots visible looking down | NEEDS-ASSET | M | Duty boots mesh for the GASP body |
| 35 | Pant cuff sway, knee creases | TODO | L | Cloth sim or corrective morphs |
| 36 | Torso turn lags behind flicks | DONE | – | `LookLag*`, `ChestRotationFollow` |
| 37 | Recoil flinch into the mount | DONE | – | Camera kick from `WeaponDynamics` |
| 38 | Fatigue: uneven gait | PARTIAL | M | Hold fatigue only (`LFHoldMotion`) |
| 39 | Landing compression scales with fall | PARTIAL | S | `LandingKick` is fixed size |
| 40 | Wall-brush shoulder bump | TODO | S | |
| **Weapon** |||||
| 41 | Free-aim deadzone with soft bleed | DONE | – | `LFFreeAim.h` |
| 42 | Hybrid ADS 10–15° cant, FOV 95–102 | DONE | – | `AimCantDeg` 13.5, `SightViewFOV` 98 |
| 43 | Shoulder-pivot sway | PARTIAL | S | Sway pivots near the muzzle; no shoulder pivot |
| 44 | Wrist-pivot recoil break | PARTIAL | S | |
| 45 | Eye-to-sight parallax on strafes | DONE | – | Sight eye offset, strafe lag |
| 46 | Trigger finger indexed until ready | DONE | – | Category 17 Fingers |
| 47 | Two-stage trigger take-up | DONE | – | `TriggerPull` |
| 48 | Support palm socket lock | DONE | – | `VB_ik_hand_l` socket, `GetLF9SupportSocket` |
| 49 | Forearm twist bones | PARTIAL | M | GASP body has twist bones; not driven by the IK |
| 50 | Glove knuckle/palm morphs | TODO | L | |
| 51 | Sleeve cuff slides 1–2 cm | TODO | M | |
| 52 | Wall compressed-ready | DONE | – | `LFObstruction`, `GetWallTuckAlpha` |
| 53 | One-handed / injured stance | TODO | M | |
| 54 | Tactical vs slide-lock reloads | PARTIAL | M | One reload path |
| 55 | Stress reload fumble | TODO | M | |
| 56 | Brass in witness holes, loaded indicator | TODO | M | Needs magazine/chamber detail on the LF-9 |
| 57 | Slide locks back on empty | DONE | – | Slide-lock state |
| 58 | Overhand rack vs slide release | TODO | M | |
| 59 | Draw/holster acceleration curve | PARTIAL | S | Draw exists; linear blend |
| 60 | Rifle sling physics | TODO | L | No rifle in the slice yet |
| **Ballistics** |||||
| 61 | Gravity + quadratic drag | DONE | – | `LFBallistics` |
| 62 | Multi-pulse recoil | DONE | – | Three pulses: barrel, slide bottoming (16 ms), return to battery (`LFWeaponProfile`) |
| 63 | Right-upward torque bias | DONE | – | `YawBiasDeg` 0.8 to the strong side, `RollBiasDeg` |
| 64 | Barrel heat shimmer | TODO | M | |
| 65 | Randomized brass ejection | DONE | – | |
| 66 | Brass bounces off surfaces | DONE | – | Physics bounce on hard floors; carpet and rubber mats kill it (2026-12-10) |
| 67 | Persistent brass | DONE | – | Cases stay, capped |
| 68 | Steam off brass in cold puddles | TODO | S | |
| 69 | Dropped-mag physics | DONE | – | Empty magazine drops as its own physics body (`DroppedMag`) |
| 70 | Poncelet penetration | DONE | – | `LFBallistics` |
| 71 | Grazing ricochet | DONE | – | |
| 72 | Post-penetration deflection/tumble | PARTIAL | S | |
| 73 | Concrete spall craters | DONE | – | `LFImpactDebris` |
| 74 | Wood exit splinters | DONE | – | |
| 75 | Tempered vs annealed glass | DONE | M | Parked cars: side and rear panes (tempered) cut out whole where shot and pour cubes; windscreen (laminated) stays in. Motel windows stay annealed |
| 76 | Sheet-metal dimples + paint-chip rings | TODO | S | |
| 77 | Drywall gypsum plumes, both sides | DONE | – | |
| 78 | Target staple flutter + stand rock | DONE | – | `LFRangeTarget` |
| 79 | Overlapping holes tear together | TODO | M | |
| 80 | Muzzle blast flutters paper within 1 m | PARTIAL | S | |
| **VFX** |||||
| 81 | Jagged 1–2 frame star | DONE | – | `M_MuzzleStar` (57d9c5d) |
| 82 | 1-frame shadow-casting muzzle light | DONE | – | |
| 83 | Ejection-port gas puff + ember | PARTIAL | S | Puff done, no ember |
| 84 | Barrel smoke thread curling | DONE | – | `LFGunSmoke` threads |
| 85 | Unburned powder sparks in the dark | TODO | S | |
| 86 | Smoke invisible in dark, flares in a beam | DONE | – | |
| 87 | Ceiling-stratified haze | DONE | – | Indoor haze |
| 88 | HVAC downrange drift | PARTIAL | S | Ambient air exists; not set downrange |
| 89 | Blast dust kick off shelves/floor | TODO | S | |
| 90 | Concrete impact dust in light cones | DONE | – | |
| 91 | Gypsum mist lingering | PARTIAL | S | |
| 92 | Paper confetti falling | DONE | – | |
| 93 | Shutter-smeared ricochet sparks | PARTIAL | S | Sparks; no streak |
| 94 | Puddle splash crowns + ripples | TODO | M | |
| 95 | Subtle lit tissue aerosol | TODO | M | Keep it subtle and physically lit |
| 96 | Dust motes in light shafts | TODO | S | |
| 97 | Rain splash mist over asphalt | TODO | M | |
| 98 | Wind-blown trash/leaves | TODO | M | |
| 99 | Breath vapour outdoors | TODO | S | |
| 100 | Soot on cover when firing close | PARTIAL | S | Static divider soot; none placed at runtime |
| **Light** |||||
| 101 | Feathered dual-cone WML | DONE | – | 37e2c45 |
| 102 | Tactical flashlight IES | NEEDS-ASSET | S | An IES file, or an authored profile |
| 103 | Volumetric beam in haze/smoke/rain | DONE | – | `FlashlightVolumetric` 1.4 |
| 104 | Near-field bounce + sensor darkening | DONE | – | `FlashlightNearScale`, metering |
| 105 | Spill-edge tint ring | TODO | S | |
| 106 | Batwing IES on fixtures | NEEDS-ASSET | S | Fixture IES files |
| 107 | Per-fixture 4100–5100 K, ±15% | PARTIAL | S | One temperature |
| 108 | Ballast flicker synced light/emissive/buzz | PARTIAL | M | Motel flicker; buzz needs audio |
| 109 | Dead fixtures, dark pools | TODO | S | |
| 110 | 2200 K sodium vs 6000 K WML | PARTIAL | S | Sodium lot lights |
| 111 | Neon in puddles | PARTIAL | S | |
| 112 | CRT bounce light | PARTIAL | S | |
| 113 | Exit-sign spill | PARTIAL | S | |
| 114 | Unlit trap | DONE | – | No lights past X=2100 |
| 115 | VSM contact shadows | PARTIAL | S | |
| 116 | Lumen colour bleed | DONE | – | |
| 117 | No skylight leak indoors | DONE | – | `IndoorSkyLightMax` 0.1 |
| 118 | Clipped white diffusers | DONE | – | |
| 119 | Brass specular glints | PARTIAL | S | |
| 120 | Weapon/forearm self-shadow in flash/WML | DONE | – | Muzzle light casts shadows |
| **Materials** |||||
| 121 | 4K concrete with bugholes | PARTIAL | S | Pitted 4K tried and rejected (repeat showed) |
| 122 | Rubber cove at seams | DONE | – | Coves, flat (37e2c45) |
| 123 | World-aligned walls/floors | DONE | – | `M_RangeScanned` |
| 124 | Per-instance UV offsets | DONE | – | `M_Prop4K` |
| 125 | True-scale 8 mm perforations | DONE | – | Tiling 3.6 |
| 126 | Rubber mat polish, oil, brass scuffs | PARTIAL | S | Mat in; no wear layer |
| 127 | Directional scorch on dividers | PARTIAL | S | Soot decals, not directional |
| 128 | Boot-scuffed range lines | TODO | S | |
| 129 | Peeling hazard tape | TODO | S | |
| 130 | Multi-stage wet asphalt | PARTIAL | S | `Wet` / `Puddle` |
| 131 | Puddle rain ripples | TODO | S | |
| 132 | Rain streaks under eaves | PARTIAL | S | `Streaks` |
| 133 | Efflorescence on block | TODO | S | |
| 134 | Rust drips under bolts/AC/boxes | TODO | S | |
| 135 | Water-stained sagging ceiling tiles | PARTIAL | S | Stains, no sag |
| 136 | Faded 80s carpet with worn paths | PARTIAL | S | DirtyCarpet |
| 137 | Peeling paint round sills/AC/baseboards | PARTIAL | S | |
| 138 | Fine ripstop/twill sleeves | DONE | – | 37e2c45 |
| 139 | Stitched glove + velcro tabs | PARTIAL | S | Stitches; no velcro tabs |
| 140 | Holster wear on slide edges/sights | TODO | S | |
| **Architecture** |||||
| 141 | 2–15 mm chamfers | DONE | – | `lf_bevel.py` (494e8b2) |
| 142 | Steel C-channel caps on dividers | TODO | S | |
| 143 | Gusseted brackets | DONE | – | 494e8b2, chipped paint d4bd643 |
| 144 | Overhead target-carrier rails | PARTIAL | M | |
| 145 | Caged strip-light housings | PARTIAL | S | |
| 146 | Conduit, boxes, cables | TODO | M | |
| 147 | Galvanized HVAC duct | TODO | M | |
| 148 | Wheel stops | TODO | S | |
| 149 | Oil stains in stalls | TODO | S | |
| 150 | Weeds in cracks | TODO | S | |
| 151 | Gutters/downspouts | TODO | S | |
| 152 | Storm drains/manholes | TODO | S | |
| 153 | Dumpster enclosure | TODO | M | |
| 154 | Bent blinds, blackout drapes | TODO | S | |
| 155 | Switches, outlets, thermostat, smoke detector | TODO | S | |
| 156 | Scuffed baseboards/frames | TODO | S | |
| 157 | Range clutter, generic rules placard | TODO | M | |
| 158 | Walkway litter | TODO | S | |
| 159 | Vending/ice alcove | PARTIAL | M | Ice and soda glows; no alcove dressing |
| 160 | Room plates, stickers, 5/7/15/25 YD stencils | TODO | S | |
| **Characters** |||||
| 161 | SSS skin, pores, wet eyes | PARTIAL | M | MetaHuman suspect; check settings |
| 162 | Idle blink/breath/weight shift | TODO | M | |
| 163 | Cloth wrinkles | TODO | L | |
| 164 | Proper footwear | NEEDS-ASSET | S | The test suspect is barefoot |
| 165 | Physical hit flinch | PARTIAL | M | |
| 166 | Clamped ragdoll joints | PARTIAL | M | |
| 167 | Realistic segment masses | TODO | S | |
| 168 | Crumple collapse | TODO | M | |
| 169 | Weapon drop physics | TODO | S | |
| 170 | Blood pool spreading downhill, rough 0.08–0.15 | TODO | M | Keep it subtle |
| 171 | Directional exit spatter | TODO | S | |
| 172 | Flashlight-blinded reactions | TODO | M | |
| 173 | Imperfect suspect posture | TODO | M | |
| 174 | Stumble/trip | TODO | M | |
| 175 | Wounded locomotion | TODO | L | |
| 176 | Facial tension/panting | TODO | M | |
| 177 | Foot IK + contact shadows | TODO | M | |
| 178 | Rain-wet shoulders/hair | TODO | S | |
| 179 | Suppression flinch to cover | TODO | L | |
| 180 | Randomized idles | TODO | M | |
| **Audio** |||||
| 181 | Mic clipping, first 10–15 ms | NEEDS-ASSET | S | DSP can be built; needs gunshot recordings to hear it |
| 182 | AGC ducking −14..−18 dB | NEEDS-ASSET | S | Same |
| 183 | Range slap-back + reverb | NEEDS-ASSET | S | Same |
| 184 | Motel L-wing echo | NEEDS-ASSET | S | Same |
| 185 | Brass clinks per surface | NEEDS-ASSET | S | Clink recordings |
| 186 | Weapon foley | NEEDS-ASSET | M | |
| 187 | Clothing/duty-belt rustle | NEEDS-ASSET | M | |
| 188 | Breathing + mic wind | NEEDS-ASSET | S | |
| 189 | Surface footsteps | NEEDS-ASSET | M | Per-surface steps |
| 190 | Range HVAC hum | NEEDS-ASSET | S | Could be synthesised |
| 191 | 60 Hz ballast buzz | TODO | S | Can be synthesised |
| 192 | Rain ambience per surface | NEEDS-ASSET | S | |
| 193 | Gutter drips | NEEDS-ASSET | S | |
| 194 | Ice/vending drone | TODO | S | Can be synthesised |
| 195 | Distant city wash | NEEDS-ASSET | S | |
| 196 | Supersonic crack vs subsonic whiz | NEEDS-ASSET | S | |
| 197 | Per-material impact foley | NEEDS-ASSET | M | |
| 198 | Occlusion low-pass | TODO | S | Engine feature; needs sounds to hear |
| 199 | Speed-of-sound delay | TODO | S | Needs sounds to hear |
| 200 | Mic wind pop / switch click | NEEDS-ASSET | S | |

## Plan

Batches go in this order. Each one ends with captures, tests, a commit to gasp and a cherry-pick to main.

1. **Range and pistol feel:** the TODO/PARTIAL items in 41–67, 81–90, 101–129, 141–147, 157 and 160.
2. **Camera/sensor and body:** 1–17, 20 and 21–40.
3. **Motel:** 130–137 and 148–159, plus the earlier look gaps (walkway too white, green fluorescent cast and grime, stairs and room too dark).
4. **Terminal ballistics and VFX:** 68–80 and 91–100.
5. **Characters and ragdoll:** 161–180.
6. **Audio:** 181–200, once there are sounds.

Two exclusions:
- Nothing is copied from another game.
- Blood and tissue effects stay subtle and physically lit.
