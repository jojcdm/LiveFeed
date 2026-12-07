# Handgun spec (LF-9 duty pistol)

Source: the coordinator's condensed spec, 2026-12-07. The full version is in the coordinator's handoff file.

Tags:
- **[M]** measured or a factory spec
- **[E]** estimate

Jack chose real chest-cam aiming: the sights never line up with the camera.

## Gun

An original, unbranded full-size 9 mm striker pistol called the "LF-9 duty pistol". No real brand appears anywhere in the code or UI.

Assets:
- mesh `SKM_Pistol`, with the bones Slide and Magazine and a Muzzle socket
- animations `ABP_TP_Pistol`, `AO_Pistol`, the ADS poses, Fire, DryFire, Equip and Reload

| | |
|---|---|
| Length / slide / barrel / sight line | 202 / 186 / 114 / 165 mm [M, common police 9 mm factory specs] |
| Mass | 0.708 kg empty, 0.945 kg loaded, 11.5 g less per round fired |
| Trigger | 26 N |
| Capacity | 17+1 |

## Ammunition and recoil (`Pistol_9mm` profile)

- **Load:** 124 gr (8.04 g) bullet at 350 m/s.
- **Impulse:** about 3.15 N·s a shot (2.81 from the bullet, about 0.35 from the gas). That gives free recoil of about 3.3 m/s and 5.2 J.
- **Timing:** the muzzle rotates only after the bullet leaves, so the shot goes where the barrel pointed at trigger break.
- **Slide cycle:**
  - under 50 ms (the select-fire version runs at 1,100–1,200 rpm)
  - the Slide bone moves back about 30 mm and is home within about 50 ms
  - the case ejects to the right
  - the slide locks back on the last round
- **Gating:** no shot before the slide is in battery and the trigger has reset.

## Muzzle flip

The gun rotates around the grip, through wrist and elbow springs.

- Measured with Mantis sensors on a subcompact: 5° with a firm grip, 15° moderate, 25° loose.
- Peak, full size:
  - about 6° two-handed when calm
  - about 12° stressed or fatigued (tied to the heart-rate value)
  - about 20° one-handed
- The peak comes at 60–80 ms.
- Back on the aim point in 0.12 s calm, 0.4 s stressed (measured averages), and much slower one-handed (measured 1.7 s average).
- Each shot varies randomly by ±25%, with a slight tilt to the strong side (recoil angle about −7°, side spread about 0.6°).
- Fast shooting stacks the flip and the rounds land high. That's the realism: there's no fire-rate cap beyond the mechanics.

## Camera recoil

About 0. The real clips show no measurable chest-cam jolt from pistol fire. At most a 0.1–0.2° flinch.

## Sway (no crosshair)

- Barrel tremor in two pairs of bands:
  - 2.6 Hz vertical and 4.1 Hz side to side
  - 8.8 Hz vertical and 9.4 Hz side to side
- Side to side is bigger than vertical. Fore-aft is about half.
- The postural drift and breathing layers stay, scaled to about 1.5–2× the rifle's (no shoulder stock).
- One-handed: about 2×.
- Settling: sway drops over about 2 s of a steady hold (experienced shooters about 2 s, novices about 3 s).
- Heart rate after a sprint raises the tremor.

## States and chest-cam presentation (measured from the real clips)

- **Holstered:** no gun.
- **Draw:** about 1.2–1.8 s. The gun rises from the lower right.
- **Low ready** (the default with the gun out):
  - muzzle about 45° down
  - gun at or half out of the lower-right edge of the frame
  - the barrel only partly follows look pitch
- **Compressed or high ready** (optional toggle): gun close to the chest, below the camera's line of sight.
- **Aim** (hold RMB):
  - The arms push out to eye level, 55–65 cm in front of the eyes.
  - In the chest cam the pistol sits near the top centre of the frame, small (about 6% of the frame width).
  - The right arm comes in from the lower right, and the support hand is visible.
  - The sights must not line up with the camera. The camera's +6° up-pitch may be brought down in this mode.
  - The barrel converges on the aim point (a trace from screen centre) through the arm springs, with lag.
  - The transition takes about 0.3–0.4 s.
- **Fire:** trigger break, 1-frame flash, slide cycle, brass, flip and return.
- **Reload:**
  - The gun comes close to the lens (big and out of focus in real footage).
  - A tactical reload keeps the partial magazine.
  - An empty reload has slide lock and release.
- **Weapon light:** F toggles it, using the current flashlight values.

## Flash and sound

- **Flash:**
  - one rendered frame
  - small and orange-white
  - relatively bigger than the rifle's, because of the short barrel
  - lights nearby surfaces for that frame only
- **Sound:** a placeholder for now. It goes through the bodycam mic chain later.

## Server

Fire stays server-authoritative with validation. The barrel-vs-view check is widened as needed for low ready.

## Tests

Automated tests:
- the impulse
- flip peak timing and return within targets
- no fire before the slide returns
- aim-state barrel convergence
- a 30 vs 144 fps match

Screenshots:
- Four screenshots go into `Saved\Handgun`: low ready, aiming, mid-recoil and reload.
