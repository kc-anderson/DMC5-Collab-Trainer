# Status

_Last updated: 2026-12-14 (session 1, late)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
0. **Crash: Just Judgement Cut with Doppelganger** (friend's report, Dec 15). Every option except Turbo was disabled.
   Unknown which build the friend had, and no logs yet. Checked statically: all 16 DoppelWeaponSwitcher hook sites
   match TU6 instruction for instruction, including the registers/fields the detours read around them (`r13+0x17F0`,
   `rdi+0x1C3D`, `rdi+0x18B0`). If the friend's build is older than `bb8ac36`, the naked-asm `call [abs32]` bug is the
   prime suspect. Next: Kris reproduces on the current build (Vergil, doppel out, JJC), then read
   `re2_framework_log.txt` + the trainer log + `Collab Trainer\Log\collabtrainer_crash.dmp`.
   Same report: the doppel spawns with the weapon held at summon time; resummoning (d-pad) doesn't swap it. The friend
   isn't sure that ever worked, so low priority.
1. **REFramework menu didn't expand (one run on `bb8ac36`); not reproducible on the next launch.** Latent
   candidates if it comes back: the trainer re-creating its WndProc hook on swapchain reset can unhook REF; the trainer's
   `RE_TOGGLE_CURSOR` (WM_APP+1, `l_param=0`) is read by REF as the game's cursor state.
2. **Crash on Dante style switch: fixed (`bb8ac36`), confirmed by Kris.** Cause in PORTING-TU8.md rule 5.
3. Co-op Trainer 1.3.19 coexistence untested.
4. CI: `.github/workflows/build.yml` (from upstream) failed on every push (deprecated upload-artifact v2). Fixed to
   checkout/upload-artifact v4, Release, main only, artifact = sssiyan.dll. Deps are vendored, so `.gitmodules` is gone.
5. DX11 is not supported together with current REFramework (trainer's D3D11 hook refuses to stack on REF's vtable
   hook, so no crash but no UI). Kris runs DX12.

## Remaining work
Done at the end of session 1 (build `7059128`, version `v1.23ca-TU8.1`, CI green; **not yet tested in game**):
- Input plumbing: one WndProc hook per window (no more unhooking REFramework on resets); trainer cursor requests
  marked internal (`l_param=1`).
- Diagnostics behind `Verbose=1`; SDK type dump moved to debug level (log goes from ~4 MB to small).
- DoppelWeaponSwitcher `fixparameter` moved to the correct function (WeaponYamatoPL.createShell, r15). The first
  pick was wrong.
- EnemyFixes Cerberus thunder-wave fix ported (comiss/cmovbe codegen).
- AssetSwapper ported (all 6 hooks resolve on TU8).
After that: 1.24h fixes triaged (`docs/UPSTREAM-1.24-TRIAGE.md`; 3 applied). The Bayonetta Dante skin shipped in
the 1.23ca package (pl0100/pl0130/pl0131 Dante body + ui2100 player-select portrait) is excluded from the test package
by `build_tu8.bat`.
Next: Kris/friend test reports.

## Feature port from 1.24h (Kris: "we want to be the ultimate trainer"), planned for the next session
1.24 added (upstream `3aa32ee`): Breaker Switcher V5 (`LuaDevilBreakerSwitcher` + `Scripts/BreakerSwitcher.lua`),
Hold to Mash (`HoldToMash` + `Scripts/HoldToMash.lua`), Doppelganger weapons via Lua (`LuaDoppelWeaponSwitcher` +
`Scripts/doppelweaponswitcher.lua`, `vergilloadweaponoverride.lua`), NeoBalrog (`BalrogScript.lua`), No One Takes
Damage, Dante Long Barrel charge multiplier (`ChargeChecker`), menu Turbo, Taunt Selector updates, Enemy HP in Orbs
changes (file exists in 1.23ca; diff it).
The Lua-based ones need 1.24's embedded Lua runtime: `dependencies/lua`, `src/LuaMod.hpp`, `src/fw-imgui/ImGuiLua.*`,
`Scripts/PlayerManipulator.lua`, `enumerator.lua`. That's a separate trainer Lua state, not REFramework's. Order:
(1) native features (NoOneTakesDamage, ChargeChecker/Long Barrel, menu Turbo, Taunt Selector, HP in Orbs) adapted to
1.23ca's hook API; (2) the Lua runtime + LuaMod base; (3) the Lua mods. Every new hook site must be verified on TU8
(the 1.24 patterns are TU7). Caution: Kris said 1.24 *broke* doppel weapon switching. Keep 1.23ca's native
DoppelWeaponSwitcher as default and add the Lua doppel weapons as a separate, optional mod.
 Specifically verify AssetSwapper (costume swap list in the costume select screen),
Cerberus fight with Enemy Fixes on, doppel JCE/weapon switching.

## Test priorities once input works
Vergil air trick (`VergilAirTrick`, `VergilAirTrickNoSS`), Doppelganger weapon switching (`DoppelWeaponSwitcher`;
check the log for `[DoppelWeaponSwitcher] check: ... MATCH`), enemy spawner / swapper / wave editor, Bloody Palace
start, then everything else.

## Feature status
- **Known broken / disabled:** none at load time as of `7059128` (AssetSwapper and the Cerberus sub-fix ported, untested).
- **Changed behaviour:** InfDT now holds `app.Player.devilTriggerGauge` at max from `on_frame` (TU8 removed the
  hooked `minss`). Functionally the same, but it's implemented differently.
- **Loads, untested in game:** everything else. Patterns are verified against the TU6→TU8 function map, but
  verification ≠ gameplay test. Treat every feature as unverified until Kris has tried it.
- `PositionHooks` is not instantiated in 1.23ca and is ignored.

## Session log
- **2026-12-14, session 1:** repo analysis, TU6/TU8 binary matching pipeline, 74 patterns re-derived, ~40 statics
  remapped, name-resolved hooks, soft-fail init, AOB cache verification, DX11 crash fix, boot-race fixes, input
  bisect. Repo created; history = upstream `6bd6dec` + port commits.
