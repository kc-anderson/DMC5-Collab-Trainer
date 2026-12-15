# Idea: Cavaliere – Pedal to the Metal

_Status: design + initial leads only. Nothing implemented. Proposed 2026-12-15 by Kris._

An optional trainer mod that turns Cavaliere's Swordmaster move **Full Throttle** into a held, steerable ride,
and lets **Combo B** chain whenever it connects.

## Design (Kris)

### Full Throttle → Pedal to the Metal
- **Vanilla:** Dante rides the bike straight at the enemy over a fixed distance, wobbling on the way, and pops a
  wheelie just before the hit. There is no movement control during the animation.
- **Mod:**
  - Dante keeps riding **as long as the button is held**.
  - The **left stick steers**.
  - The bike drives **straight**, with no wobble while cruising.
  - The vanilla wobble animations are reused as turn starts: the **left wobble** starts a left turn and the
    **right wobble** starts a right turn.
  - **On contact with an enemy**, Dante goes into **Cavaliere Combo B** instead of dismounting, so the ride
    chains into the combo.
- Purpose: getting around on the bike, plus a mobile opener into Combo B.

### Combo B chaining
- **Vanilla:** Combo B only lets you continue the combo if it connects during its first part. If the combo
  started too far away, it can't be chained.
- **Mod:** Combo B chains whenever it connects with an enemy, at any point.

## Initial leads (current Steam build, from the IL2CPP dump and the exe)

Cavaliere's internal name is **Emperor**. Its classes:

| Class | What's there |
|---|---|
| `app.WeaponEmperor` | `doCommandFS/FP/BS/BP/BFS/BFP` (directional command moves), `rootApply` (likely where root motion is applied, so this is where to take over movement), `updateWheelSpeed`, `updateShake` (probably the wobble), `updateCollidersEnable` (when the hitboxes are live), `onOwnerActionChange`, `doUpdate`/`doLateUpdate`, `appear`/`disappear`. Enums `ShapeType` { None 0, Sword 1, Bike 2 }, `GearType` { First 0, Second 1, ... }, `ModelType`, `Actions`. |
| `app.fsm2.player.pl0100.DanteEmeperorAction` | The bike action node: `start`/`update`/`end`, `setGear`/`setNextGear`, `onAttackHit`, `setupEmperor`, `requestEffect`/`finishEffect`, `weaponEnd`. |
| `app.fsm2.player.pl0100.DanteEmeperorGearChangeAction` | Combo B (gear shifting): `checkComboSequence`, `checkInput`, `checkJudgment`, `checkShiftUp`, `checkTransition`, `isAttackHit`, `isCheckHit`, `onAttackHit`, `triggerGearUp`, `setGearChangeFrame`, `setMotionSpeedTakeOver`, `updateHitSlow`. Nested types `ShiftUp`, `AttackPhase`, `AttackWeaponType`, `FilterBit`. **The Combo B chaining condition is almost certainly in `checkComboSequence` / `checkJudgment` / `isCheckHit`.** |
| `app.fsm2.player.pl0100.DanteEmeperorGearCollisionSwitchAction` | Switches the gear collision during the action. |
| `app.fsm2.player.pl0100.DanteEmperorGearCheckCondition` | `checkGear` / `evaluate`: a state machine condition on the gear. |
| `app.fsm2.player.pl0100.DanteEmperorNextShapeCheckCondition` | Sword ↔ bike shape condition. |
| `app.fsm2.player.pl0100.Pl0100EmperorBaseCondition` | Base condition. |
| `app.player.WeaponEmperorParameter` | `getMotionFrame`, nested `MotionParam`, `SharpenParameter`. Tuning data. |
| `app.player.DanteData.EmperorData.AdvanceRollerType` | { None 0, Lv1 1, Lv2 2 }. Possibly the riding/advance upgrade levels. |
| `app.player.pl0100.weapon.EmperorActionTag` | Action tags `Bike`, `StingerJump`. |

Dante's style field (`PlayerDante +0x1888`) is read by `DanteEmeperorGearChangeAction` `checkInput`, `update`
and `end`. See DMC5-Power-Chord's `docs/NATIVE_NOTES.md` for the style system, the input pipeline and the
analysis scripts (field cross-references, disassembly with method names).

## Suggested approach (phased, each phase playable)

1. **Combo B chaining (small; do first).** Disassemble `checkComboSequence` / `checkJudgment` / `isCheckHit`
   and find the gate that ties chaining to the first part or to distance. Loosen it to "any connected hit".
   Expect a couple of test rounds.
2. **Hold to keep riding.** While the button is held during Full Throttle, keep the action in its cruise
   section: loop or hold its motion frame range (via the motion layer, or `setMotionSpeedTakeOver`-style speed
   control). Release returns to the vanilla ending.
3. **Steering.** Take over the movement in `WeaponEmperor.rootApply` (or the action's update): forward speed
   comes from the vanilla cruise speed, heading from the left stick relative to the camera. Wall and ledge
   collision must keep working, and the camera has to behave.
4. **Contact → Combo B.** Detect contact (keep the bike colliders live through `updateCollidersEnable`, or test
   enemy proximity ourselves), then start the Combo B action (`setAction` / `setCommandAction` with the right
   `Actions` id, found from vanilla Combo B).
5. **Turn animations (polish).** On a turn start, play the vanilla left or right wobble segment (motion frame
   jump), then go back to the straight cruise.

Risks: the hitbox may only be live around the wheelie. Root motion takeover can fight the action's own
movement. And the camera can be awkward during long rides.

## Where it lives

A trainer mod (`src/mods/`), optional and off by default. It can be written in C++ like the other mods, or
prototyped in the trainer's Lua side. Prototyping the logic as a standalone REFramework script first is fine
for fast iteration; then port it.
