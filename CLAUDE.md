# Working on this repo (read first)

This is a port of the SSSiyan DMC5 Collaborative Cheat Trainer **v1.23ca** (built for game update TU6)
to the current Steam build of Devil May Cry 5 (**TU8**). Kris (repo owner) tests every build on his PC;
you work in a cloud container and reach his PC through the device bridge.

Read in this order before doing anything:
1. `docs/STATUS.md`: where the work stands, what is broken, and the next step. **Keep it current.**
2. `docs/WORKFLOW.md`: how code gets from this repo to Kris's PC, how he builds/tests, where logs are.
3. `docs/PORTING-TU8.md`: everything learned about TU6→TU8 (addresses, rules, per-mod changes).
4. `docs/TOOLING.md`: the binary-diffing/analysis scripts in `tools/` and how to rerun them.
5. `docs/UPSTREAM-1.24-TRIAGE.md`: which upstream 1.24h fixes are applied, skipped or open.

## Kris's rules (non-negotiable)
- Be direct, no flattery.
- Only send him files he can test (a build, a config to try). No intermediate artifacts.
- Don't iterate blindly: when a test fails, **instrument it and read the logs** before changing approach.
  Logs: `<game>\re2_framework_log.txt` (REFramework) and `<game>\Collab Trainer\Log\DMC5_collab_trainer_log.txt` (trainer).
  You can read both yourself over the device bridge; don't make him dig.
- **Before every build he runs, do a full syntax/compile check**: `tools/syncheck/check_changed.sh <last-built-rev>` must say PASS.
- Stay on 1.23ca. Do not move to upstream 1.24 code wholesale (1.24 broke Vergil air trick, weapon
  switching with Doppelganger, and has a less stable enemy spawner/swapper). Cherry-picking specific fixes is fine.
- Downgrading the game is not an option. The TU6 exe is only an offline reference.
- `reframework/autorun/dante_power_chord.lua` (+ `reframework/data/dante_power_chord.json`) in the game folder is
  Kris's own Dante control mod. Never modify, move or delete it.
- Co-op must keep working: the community uses Dante & Raz0r's Co-op Trainer (`coop_trainer.dll`, v1.3.19 installed).

## Engineering rules learned the hard way
- **No VM/TDB/SDK calls in `Mod::on_initialize`.** It runs on the trainer's own thread, possibly before the game VM
  is up; `sdk::find_method_definition` etc. run managed code and crash. Use fixed TU8 RVAs (table in `Mod.hpp`,
  `find_method_addr`) or defer to `on_sdk_init` (game thread, after all mods initialised).
- A pattern that still matches once is **not** proof it hits the right code: TU8 moved and re-compiled a lot, several
  old patterns matched a different function. Verify with the TU6→TU8 function map (`tools/analysis`).
- In naked `__asm` detours, `call Func` for functions, never `call qword ptr [Func]` (see PORTING-TU8.md rule 5).
- Compute jump/call targets from the rel8/rel32 at the hooked instruction instead of separate patterns.
- Commit every change with a message that says *why*. Update `docs/STATUS.md` and `docs/PORTING-TU8.md` in the same
  session. Future sessions start from these files and nothing else.
