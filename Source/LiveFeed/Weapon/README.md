# Weapon handling (recoil, sway, bodycam muzzle flash)

No crosshair anywhere. The bullet leaves the rifle's `Muzzle` socket along the rifle barrel (rifle mesh +Y).
That barrel already carries the hold sway and any recoil left over from earlier shots.

## Files

| File | What it is |
|---|---|
| `LFWeaponProfile.*` | Data asset holding all the numbers below. With no asset set, the built-in defaults are an M4-type carbine firing M855. |
| `LFWeaponDynamicsComponent.*` | Fixed 1 kHz simulation: recoil force pulses into damped springs, plus band-limited hold sway, a heartbeat and exertion. |
| `LFMuzzleFlashComponent.*` | The flash as a 30 fps rolling-shutter bodycam records it: point light, flame mesh and lens band. |
| `Tests/LFWeaponDynamicsTests.cpp` | Rifle automation tests `LiveFeed.Weapon.*`. |
| `Tests/LFPistolTests.cpp` | Pistol tests `LiveFeed.Weapon.Pistol.*`. All 15 LiveFeed tests pass. |
| `LFGunSmoke.*` | Gun smoke: muzzle jet, rising cloud, port puff, wisp and indoor haze (settings asset `DA_GunSmoke`). |
| `Tests/LFSmokeTests.cpp` | Smoke tests `LiveFeed.Weapon.Smoke.*` and the range bullet-hole test `LiveFeed.Range.BulletHolesOnPaper`. |
| `LFAimSpring.h` | Critically damped direction spring: how the aimed barrel catches up with the screen-centre trace. |

## How it works

- **Recoil.**
  - Free-recoil impulse J = m_bullet·v + m_powder·v·β, with β = 1.75 for the gas-exit velocity factor.
  - J is split into three half-sine force pulses: the gas and ballistic pulse (0–3 ms, 72%), the buffer bottoming out (24 ms, 36%) and the carrier returning to battery (74 ms, −8%).
  - Those pulses drive a damped spring on each axis (rearward, rise, side). ω = 4/(ζ·T_recovery).
  - The gain is calibrated so that one shot reaches exactly the profile's muzzle rise and rearward travel. A string of shots stacks up naturally.
  - The chest camera takes 20% of the rise and 15% of the rearward shove. That 20% is Gemini's bodycam footage estimate.
- **Sway.**
  - Gaussian noise goes through RBJ band-pass filters, one each for postural drift (0.55 Hz), breathing (0.25 Hz) and physiological tremor (10 Hz).
  - Each band is normalised to an RMS value in mrad. A heartbeat kick is added on top.
  - Moving multiplies sway by 2.2 and crouching by 0.62.
  - Sprinting builds exertion over 10 s, which raises heart rate, sway and breathing rate. Exertion recovers over 45 s.
  - Profiles can breathe as a regular cycle instead of a noise band (`BreathCycleMrad*`, 15/min at rest, faster and deeper with exertion; the pistol does).
  - Arm fatigue: an aimed hold past `ArmFatigueStartSeconds` (pistol 20 s) slowly grows the sway, up to `ArmFatigueMaxMultiplier`; lowering the gun resets it.
- **Flash.**
  - Each shot picks a random flash time within the free-running 33.3 ms bodycam frame.
  - The rows are read out over 18 ms, with a 33 ms shutter at night. For frames N and N+1, the component works out which rows were exposing during the 2.2 ms flash.
  - The point light (2200 K, shadows on) and the flame mesh are lit only for those bodycam frames. Their brightness is set by the coverage and by peak × flash duration / shutter time.
  - The lens shader brightens the rows that caught the flash and darkens the rest.
  - Auto-exposure dips by 0.6 EV and recovers in about 0.3 s.
  - 18% of shots get a secondary flash, ×5 brighter and larger.
- **Network.**
  - The client fires locally for immediate recoil and flash, then sends the muzzle origin and barrel direction to the server.
  - The server rejects a shot that:
    - starts more than 75 cm from its own muzzle
    - points more than 35° off the view
    - comes faster than the cyclic rate
  - It then traces from the barrel and multicasts the flash to other players.

## Values and sources

Key: **S** means sourced. **D** means derived from sourced values. **E** means an estimate (no hard source found, tune against footage).

| Value | Used | Status | Source / note |
|---|---|---|---|
| M855 bullet mass | 4.02 g (62 gr) | S | US Army TM / SAAMI spec |
| Muzzle velocity, 16" barrel | 913.5 m/s (2,997 fps) | S | Gemini dossier; manufacturer chrono data for 16" barrels is 2,900–3,050 fps |
| Powder charge | 1.69 g (~26 gr) | E | Typical WC844 charge. Not published per lot |
| Gas velocity factor β | 1.75 | S | SAAMI/NATO free-recoil convention, 1.5–1.75 for rifles |
| Rifle mass loaded | 3.63 kg | S | Colt LE6920 (about 2.95 kg) plus a loaded 30-round PMAG |
| **Free-recoil impulse** | **6.37 N·s** (test: within 1%) | D | Gemini gives 6.37 for M855 and 6.17 for M193. **The coordinator's baseline is 6.8 N·s**, which fits a heavier charge or β = 2. The difference is within the spread between ammunition lots |
| Free-recoil energy | 5.6 J | D | Coordinator baseline is about 6 J (it uses the higher impulse) |
| Peak shoulder force | not simulated as a number | — | The coordinator baseline of 1,240 N is consistent with 6.8 N·s over a pulse of about 5 ms. Our pulses peak at about 2.4 kN over 3 ms |
| **Muzzle rise, single shot** | **1.5°** | E | **Conflict.** Gemini gives 1.5–3° (estimate, no measured AR figure). The coordinator's 0.15° Mantis figure could not be verified: the one MantisX review found (0.13–0.15°) does not name the firearm. The 1.5° value is kept until a measured value exists |
| Recovery to 2% | 170 ms (test: settled by 600 ms) | E | Gemini gives 140–220 ms. Coordinator/Mantis gives about 0.11 s. Change `RecoveryMs` to 110 to match Mantis |
| Rearward travel at shoulder | 2.0 cm | E | Gemini dossier |
| Cyclic rate | 800 rpm, semi-auto by default | S | M4 range 700–970 rpm (coordinator and TM). Test: 14 rounds in 1 s |
| Sway RMS, standing | about 1.5 mrad (test: measured 0.086° against 0.086° expected) | E | Gemini Table 7B. Bands from the postural, breathing and tremor literature (tremor 8–12 Hz) |
| Shoulder stiffness | 20–30 N·m/rad (implicit in ω) | S | Duc et al., cited by Gemini (unverified) |
| Flash duration | 2.2 ms | S | Gemini gives 2–3 ms. Coordinator: under 3 ms. The six real CPD Axon clips had no measurable own-gun flash (see `BWC_REFERENCE.md`) |
| Flash colour | 2200 K | S | Gemini dossier |
| Flash peak | 6,000 lm | E | No sourced photometric figure. Tuned so a 1-frame flash reads like footage |
| Secondary flash chance | 18% | E | Gemini gives 10–25% |
| Bodycam: frame rate, shutter type | 30 fps, rolling shutter, about 18 ms readout | S/E | Axon Body 3: 30 fps and rolling shutter (S). Readout time (E) |
| Exposure pump | −0.6 EV, about 0.3 s recovery | E | Gemini gives 200–400 ms from 8 analysed videos |

The Gemini dossier is in `%USERPROFILE%\ai-handoff\2026-12-06_gun-mechanics\results\01-...md`. Some of its citations could not be checked: treat its "S" values as secondary sources.

## Handgun: "LF-9 duty pistol" (`ULFPistolProfile`, the starting weapon)

Key as above, plus **Spec** = taken from the coordinator's handgun spec (`Docs/Handgun_Spec.md`), which was built from the handgun data Jack supplied.

The flip uses a two-stage model instead of the rifle's single spring. The force pulses drive a passive spring until the peak, and its frequency is solved so the peak lands at `PeakMs`. After the peak, an underdamped return (`ReturnDampingRatio` 0.5: the shooter pulling the gun back down) reaches 10% of the peak at `ReturnMs`, dips 1–2° below the aim point and wobbles once or twice. Once the return has started it stays on, so the swing back up does not re-enter the passive stage. The slide's forward tap (the −6% pulse) only nudges the gun forward after the peak.

Retuned 2026-12-07 from player feedback ("stiff"): a real 9 mm flip is faster and underdamped, and the old 6° was a crush-grip expert. DA_Bodycam section 12 can override all the values below marked *(DA)*.

| Value | Used | Status | Note / test result |
|---|---|---|---|
| Bullet | 124 gr (8.04 g) at 350 m/s | Spec | |
| Powder, gas factor β | 0.667 g, 1.5 | E | Picked so the impulse lands on the spec's 3.15 N·s |
| Free-recoil impulse | 3.16 N·s, 3.35 m/s, 5.3 J | D | Test `Impulse` |
| Pistol mass | 0.945 kg loaded, −11.5 g per round | Spec | Flip scales with the current mass |
| Capacity | 17+1, 2 spare magazines | Spec / E | Spare count is my choice |
| Slide | 30 mm, 46 ms cycle | Spec | Under 50 ms. Test `SlideGatesFire`: no shot before battery |
| Force pulses | 0 ms 40%, 16 ms 66%, 44 ms −6% | E | No measured pulse timing |
| Flip peak *(DA)* | 9.00° at 39 ms (was 6° at 69 ms) | E | Test `FlipPeakAndReturn` |
| Return to 10% *(DA)* | 81 ms calm, 300 ms stressed, 1.7 s one-handed (were 122 / 396 / 1600 ms) | E | Same test. Calm dips to −1.44° and crosses the aim point twice |
| Stressed / one-handed rise *(DA)* | 14.0° / 20.0° (was 12 / 20) | E | Stress follows heart rate |
| Shot-to-shot spread | ±20% | E | |
| Strong-side yaw / spread *(DA)* | 0.8° ± 0.6° | Spec / E | The sign (to the right) is an estimate |
| Cant (roll) *(DA)* | 1° ± 1.5° | E | Test: 1.0° with no randomness |
| Rearward travel *(DA)* | 4 cm (was 1.5) | E | Test: 4.0 cm |
| Camera flinch *(DA)* | 0.45° pitch, 0.2° roll with the flip, plus a 0.15° 30 Hz shake over ~0.1 s (was 2.5% of the rise) | E | Test: 0.45° / 0.20° |
| Sway bands | 2.6 / 8.8 Hz pitch, 4.1 / 9.4 Hz yaw | Spec | Magnitudes (0.3–0.75 mrad) are estimates |
| Postural / breathing | 2.0 / 1.4 mrad | Spec ×1.5–2 rifle | |
| Settling after raising | ×1.8, settles over 2 s | Spec / E | Test `Settling`: 0.05 left after 2 s |
| One-handed sway | ×2 | Spec | No key binding yet |
| Aim convergence | ω 25 rad/s, 0.35 s raise | Spec / E | Test `AimConvergence`: 15 cm miss at 67 ms, 0 at 0.5 s; same at 30 and 144 fps |
| Reload | 2.2 s tactical, 2.6 s empty | E | Tactical keeps the partial magazine |
| Flash | 1.8 ms, 5,000 lm, 2,300 K, 14 cm | Spec / E | 1 frame, small orange-white. Lumens estimated. A rolling shutter can still split it across 2 frames |
| Server angle check | 70° (rifle 35°) | D | Widened because low ready points the muzzle 45° down |

## Gun smoke (all estimates [E], tuned by eye)

| Value | Used | Note / test result |
|---|---|---|
| Muzzle jet | 5 puffs, 3–6 m/s, 10° cone, drag time 0.03 s | Test: 3.3 m/s mean at the muzzle (port puffs included), 0.17 m/s forward left after 0.1 s |
| Cloud rise | 0.18 m/s, taken up over 0.5 s | Test: 0.178 m/s at 1.5 s |
| Swirl | 5 cm/s at 0.6 Hz | |
| Growth | 5 cm + 16 cm/√s, max 60 cm | |
| Lifetime | 3 s indoors (±25%), ×0.5 outdoors | |
| Opacity | puff card peak 0.35 (soft noisy edge, thinner as it spreads), port 0.2, wisp 0.12, haze 0.06 | A shot's plume reads at roughly 0.05–0.15 |
| Haze | 1 puff per shot indoors, 50 → 300 cm, 14 s, cap 40 | Test: 17 haze puffs after 17 shots, under both caps |
| Wisp | after 0.15 s without a shot, 1.6 s, 10 puffs/s, ×1.8 at slide lock | |
| Air current | 0.3 m/s downrange on the range | NIOSH range ventilation 50–100 ft/min (0.25–0.5 m/s) at the firing line [S] |
| Budget | 600 puffs | |

## Ballistics (`LFBallistics.*`)

Bullets fly as projectiles. Each step of 2 ms applies gravity and quadratic drag, a = −k|v|v with k = ½ρ·Cd·A/m.

- **Drag coefficients** are plain Cd at the usual speed, not G1 ballistic coefficients:
  - 9 mm 124 gr round-nose FMJ: Cd 0.29, k = 1.42e-3 /m. This gives 326 m/s at 50 m. Published 124 gr tables give about 323 m/s at 50 yd.
  - 5.56 M855: Cd 0.25. This gives 828 m/s at 100 m. Published: 2,970 → about 2,700 fps at 100 yd.
- **Penetration** uses dE/dx = −a(1 + E/Eref), with Eref = the bullet's energy at 350 m/s. Here a = ½ × resistance × (A/A₉ₘₘ) × CoreHardness, times TumbleFactor in flesh. With a constant drag the 9 mm would stop in E/R cm; this form lets slower bullets cut deeper per joule and makes fast rifle bullets lose energy faster.
- **Resistance in J/cm for the 9 mm reference.** All values are estimates [E], tuned to published tests:

  | Material | J/cm | Tuned to |
  |---|---|---|
  | Concrete | 4000 | A 2 mm crater |
  | Steel | 20000 | |
  | Sheet metal | 2000 | 0.8 mm skins; about a third of the energy per skin. Car-door tests show 9 mm getting through both skins of a door |
  | Glass | 200 | 0.5 cm pane; FBI-style auto-glass tests show 10–25% speed loss and a few degrees of deflection |
  | Drywall | 45 | ½" panels; about 15 cm of gypsum to stop. Box-of-truth style tests pass a 9 mm through many panels |
  | Wood | 35 | About 20 cm of pine for a 9 mm |
  | Rubber | 25 | |
  | Flesh | 10.5 | 9 mm FMJ stops at about 65 cm in 10% gel (published 60–75 cm). M855 has TumbleFactor 5, so it stops at about 57 cm (published 30–60 cm, with fragmentation) |
  | Paper | 1 | |

- **Ricochet critical angles** are estimates [E] from the common rules of thumb (concrete about 15°, hard steel 30–40°, glass under 10°).
