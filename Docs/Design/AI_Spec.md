# Bluebird suspect behaviour

LF suspect decisions run on the authority in standalone and on the server in co-op. Replicate state, held-item disposition, facing intent and animation start time. Keep stimulus memory private to each actor. Clients render cues from those decisions. Appearance follows the [character manifest](../../ArtRef/Bluebird_Motor_Inn_Handoff_Pack.md) [S].

## Authoring profiles

Every number in the following tables and rules is a fictional game estimate [E]. Cone is full horizontal angle about current facing. Range is horizontal metres with an unobstructed eye-to-capsule trace. Use authored Dark/Lit volumes at the observed actor, independent of camera auto-exposure. Lit wins in overlaps. Standing rain is included in these defaults.

| Profile [E] | Cone | Dark / lit range | Gunshot / walking step radius | Visual confirmation | Search / flee speed |
|---|---:|---:|---:|---:|---:|
| Lookout | 110° | 8 / 18 m | 30 / 4 m | 0.80 s | 105 / 310 cm/s |
| Enforcer | 95° | 9 / 17 m | 25 / 3 m | 1.10 s | 95 / 245 cm/s |
| Shooter | 100° | 10 / 20 m | 28 / 4 m | 0.95 s | 115 / 280 cm/s |

Crouched steps use 0.5× radius, sprint steps 1.5×. Use shortest connected acoustic portal path; each shut door adds 5 m to path cost. A heard event records the emitting room or outdoor sector. Visual contact records the last seen point and time. A new sighting requires continuous visibility for the profile confirmation time. Interrupted confirmation resets.

| State | Entry, action and exit |
|---|---|
| Idle | Lookout waits beside vending, enforcer listens in office, shooter waits in upper ajar room. Sound in radius or glimpse enters Alerted. |
| Alerted | Turn toward stimulus. Confirmed officer plus visible threatening action (firing or weapon raised toward actor) triggers the role response below. Otherwise enter Searching after 1.5 s. |
| Searching | Walk to reachable last observed point or sector marker. After 6 s there without new evidence return to Idle. Fresh stimuli refresh Alerted. |
| Engaging | Armed profiles only. Require confirmed visible threat and a clear shot trace. Lose sight for 1.0 s to enter Searching; suppress firing immediately on occlusion. A dropped weapon ends engagement. |
| Fleeing | Move to a reachable marked exit. Crossing it records Departed and retires the actor. A blocked exit for 2 s triggers Surrender. |
| Surrender | Put held item down once, show open hands, stop hostile actions. Remain compliant through subsequent lights, sounds and player swaps. |

On a confirmed threat the lookout flees, the enforcer retreats to the nearest reachable tagged shelter and surrenders if commanded there, and the shooter engages if armed. The enforcer may engage only while armed, sheltered and observing active fire. If the shooter sees a compliant companion and receives a command, enter Surrender. A command means an authority-validated audible player interaction within 8 m. An unarmed actor receiving it surrenders immediately. Incapacitation interrupts every state and clears queued actions. Resolve simultaneous events in order: incapacitation, surrender, departure, threat, curiosity.

## Visibility, misses and light

| Eligible attack, lit target [E] | At or below 5 m | Above 5 through 12 m | Above 12 m to sight limit |
|---|---:|---:|---:|
| Lookout (unarmed) | 0% | 0% | 0% |
| Enforcer | 35% | 20% | 10% |
| Shooter | 45% | 30% | 15% |

These are encounter tuning probabilities per authorized attack event. Multiply by 0.60 in Dark. Server rolls eligibility to aim at the visible capsule; other rolls use a cosmetic miss directed into an authored safe backdrop. Obstruction cancels damage, including during animation. A visual miss cannot generate a second damage event. Shelter selection uses shortest reachable path to a free authored prop marker with an occluding hull. Release reservation on departure, interruption or state change. With no marker, enforcer flees and shooter may surrender to a command.

A direct unoccluded weapon-light hotspot on an actor for 0.25 s produces a hand-shield animation for 0.65 s and interrupts a queued attack. Cooldown 4 s per actor across all players. Visible spill on scenery creates an Alerted stimulus at the lit surface. The actor must still see the officer to confirm identity. In co-op retain the last confirmed visible threat until lost, then use the freshest confirmed alternative. Never share one suspect’s contact with the whole motel.

Acceptance: walk behind closed geometry with the light on; no visual contact. Stop mid-confirmation; the timer resets. Repeatedly toggle lights during surrender; hands stay visible. Block the fleeing lookout’s exit; surrender resolves once. Replay simultaneous surrender and attack events with a remote observer; the observer sees the item drop and takes no queued damage.
