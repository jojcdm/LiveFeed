# Injury and incapacitation

Use a single LF damage resolver on the authority for the officer and all suspects. Standalone follows that same path. Values model encounter pacing. They are editable game points, independent of real wound severity or protective equipment ratings. Weapon labels follow the brief. Every numeric tuning value and worked example below is an estimate [E].

## Resolve a contact

Each confirmed projectile contact has an event ID, target, impact zone and ammunition profile. Reject duplicate events per target. Use the first blocking surface. A character mesh maps head/neck, torso, arms/hands and legs/feet to the rows below. An unmapped body bone inherits the nearest mapped parent; capsule-only fallback uses torso. Only a hit on a living, active actor spends health.

| Authored zone [E] | 9 mm points [E] | 5.56 mm points [E] | Visible response |
|---|---:|---:|---|
| Head/neck | 38 | 46 | Brief camera or posture dip |
| Torso | 32 | 40 | Guarded breathing |
| Arms/hands | 20 | 24 | Flinch and recover held pose |
| Legs/feet | 20 | 24 | Shortened stride |

The officer and vest-wearing enforcer begin with 30 guard points [E]; lookout and shooter have 0 [E]. The shooter’s pouch rig is costume. The outfit distinction follows the [art handoff](../../ArtRef/Bluebird_Motor_Inn_Handoff_Pack.md) [S]. For torso contacts spend guard up to the incoming damage; subtract the remainder from health. Other zones bypass the pool. Guard persists across state changes, with no recharge. Example [E]: an enforcer at 100 health and 30 guard hit once in the torso by the 5.56 profile finishes at 90 health and 0 guard.

## Wounds and player control

Start each active actor at 100 health [E]. Clamp at 0 [E]. Health remains at its new value until a fresh scenario or explicit checkpoint restoration. Time, hiding, surrender and reconnecting grant no recovery. Use the lowest reached health band for presentation:

| Remaining points [E] | State and control |
|---|---|
| Above 65 | Active. Use baseline movement. |
| Above 25 through 65 | Wounded. Guarded idle and an audible exertion cue on movement start. |
| Above 0 through 25 | Seriously wounded. Disable sprint. Player walking cap 110 cm/s; crouching retains its existing cap. AI locomotion capped at 110 cm/s. |
| 0 | Incapacitated. Cancel fire, interaction and navigation. Lower the camera with the body, then hold the view for the handover. |

A leg hit that spends health caps ground speed at 90 cm/s for 1.5 s [E]. An arm hit that spends health interrupts the held pose for 0.35 s [E]. Repeat hits refresh the relevant timer. Apply the lowest active speed cap. The officer’s ordinary walk, sprint and crouch speeds are respectively 150, 450 and 100 cm/s [S]. [Project handoff](../../HANDOFF.md)

Incapacitated is a terminal encounter state. Record the location and whether help was requested. Leave medical outcome unresolved. In single-player, officer incapacitation closes the attempt after a 3 s [E] handover. In future co-op keep conscious players active until the objective closes or everyone is down. Replicate health, guard, wound band, active impairment expiry and incapacitation to late joiners. Only the server closes an encounter, and only once.

## Acceptance cases [E]

- An unarmored player at 100 health hit in the leg by the 9 mm profile ends at 80; after 1.5 s the speed cap expires and health stays at 80.
- A torso hit for 32 against 30 guard spends all guard and 2 health. Replaying the event ID changes neither pool.
- At exactly 65 health select Wounded. At exactly 25 select Seriously wounded. A final hit that exceeds remaining health leaves exactly 0 and cancels a queued shot.
- Save and restore after armor depletion. Health and guard persist, and a surrendered suspect cannot resume engagement on taking damage.
