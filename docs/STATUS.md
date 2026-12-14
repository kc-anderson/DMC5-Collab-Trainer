# Status

_Last updated: 2026-12-14 (session 1, evening)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **Crash on Dante style switch (build `c618f02`), fixed after `f177be8`.** Kris used a Power Chord combo (his
   REFramework Lua mod, `kc-anderson/DMC5-Power-Chord`, which requests style changes), and the trainer crashed at
   `sssiyan+0x3E2A`: `call qword ptr [0xFFFFFFFF80003CF0]` in `PlayerTracker::royalguard_cmp_detour`. Toolchain
   issue, not TU8: see PORTING-TU8.md rule 5. **Every** naked detour that called a trainer function (37 sites:
   AirMoves, DMC3JCE, PlayerTracker style detours, VergilTrickTrailsEfx, Pl0300ControllerManager, BossDanteSetup,
   EnemyWaveEditor, VergilAirTrick, LDK, JCENoMotivationLimit, CheckpointPos, EnemyFixes, DanteAirMustang) would have
   crashed the same way when triggered.
2. **Menu works with F8** (`Keys.ini`: `KB: Menu Key=F8`). Windows never reported VK_DELETE to the game process on
   Kris's PC (two runs). Cause outside the trainer (remapper/Fn layer?); asked Kris. The pad worked in the F8 run.
3. Co-op Trainer 1.3.19 coexistence untested.
4. CI: `.github/workflows/build.yml` (from upstream) failed on every push (deprecated upload-artifact v2). Fixed to
   checkout/upload-artifact v4, Release, main only, artifact = sssiyan.dll. Deps are vendored, so `.gitmodules` is gone.
5. DX11 is not supported together with current REFramework (trainer's D3D11 hook refuses to stack on REF's vtable
   hook, so no crash but no UI). Kris runs DX12.

## Test priorities once input works
Vergil air trick (`VergilAirTrick`, `VergilAirTrickNoSS`), Doppelganger weapon switching (`DoppelWeaponSwitcher`;
check the log for `[DoppelWeaponSwitcher] check: ... MATCH`), enemy spawner / swapper / wave editor, Bloody Palace
start, then everything else.

## Feature status
- **Known broken / disabled:** AssetSwapper (TU8 restructured `setupCostumeList`; not ported).
  EnemyFixes: the Cerberus thunder-wave sub-fix is skipped (the instruction no longer exists on TU8); the rest of EnemyFixes loads.
- **Changed behaviour:** InfDT now holds `app.Player.devilTriggerGauge` at max from `on_frame` (TU8 removed the
  hooked `minss`). Functionally the same, but it's implemented differently.
- **Loads, untested in game:** everything else. Patterns are verified against the TU6→TU8 function map, but
  verification ≠ gameplay test. Treat every feature as unverified until Kris has tried it.
- `PositionHooks` is not instantiated in 1.23ca and is ignored.

## Session log
- **2026-12-14, session 1:** repo analysis, TU6/TU8 binary matching pipeline, 74 patterns re-derived, ~40 statics
  remapped, name-resolved hooks, soft-fail init, AOB cache verification, DX11 crash fix, boot-race fixes, input
  bisect. Repo created; history = upstream `6bd6dec` + port commits.
