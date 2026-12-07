# Weapon handling (recoil, sway, bodycam muzzle flash)

No crosshair anywhere. The bullet leaves the rifle's `Muzzle` socket along the rifle barrel (rifle mesh +Y).
That barrel already carries the hold sway and any recoil left over from earlier shots.

## Files

| File | What it is |
|---|---|
| `LFWeaponProfile.*` | Data asset holding all the numbers below. With no asset set, the built-in defaults are an M4-type carbine firing M855. |
| `LFWeaponDynamicsComponent.*` | Fixed 1 kHz simulation: recoil force pulses into damped springs, plus band-limited hold sway, a heartbeat and exertion. |
| `LFMuzzleFlashComponent.*` | The flash as a 30 fps rolling-shutter bodycam records it: point light, flame mesh and lens band. |
| `Tests/LFWeaponDynamicsTests.cpp` | Automation tests `LiveFeed.Weapon.*`. All 6 pass. |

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
