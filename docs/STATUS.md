# Status

_Last updated: 2026-12-14 (session 1, evening)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **REFramework menu didn't expand (one run on `bb8ac36`); not reproducible on the next launch.** Latent
   candidates if it comes back: the trainer re-creating its WndProc hook on swapchain reset can unhook REF; the trainer's
   `RE_TOGGLE_CURSOR` (WM_APP+1, `l_param=0`) is read by REF as the game's cursor state.
2. **Crash on Dante style switch: fixed (`bb8ac36`), confirmed by Kris.** Cause in PORTING-TU8.md rule 5.
3. Co-op Trainer 1.3.19 coexistence untested.
4. CI: `.github/workflows/build.yml` (from upstream) failed on every push (deprecated upload-artifact v2). Fixed to
   checkout/upload-artifact v4, Release, main only, artifact = sssiyan.dll. Deps are vendored, so `.gitmodules` is gone.
5. DX11 is not supported together with current REFramework (trainer's D3D11 hook refuses to stack on REF's vtable
   hook, so no crash but no UI). Kris runs DX12.

## Remaining work (as of end of session 1)
Can do without test feedback:
- Port AssetSwapper (FileEditor): TU8 restructured `setupCostumeList`.
- Find out what replaced the Cerberus thunder-wave instruction (EnemyFixes sub-fix); maybe TU8 fixed it in the game.
- Second look at moderate-confidence sites: DoppelWeaponSwitcher `fixparameter` (`0x3287DE`).
- Harden input plumbing: don't let WndProc hook re-creation unhook REFramework; stop cursor-message cross-talk.
- Release cleanup: put the diagnostics logging (ControllerHook every 3000 calls, DInput buffer, key-downs, UI
  heartbeat) behind a `TU8Debug.ini` `Verbose=1`. Bump the version string. Package for Fluffy Mod Manager with a short
  readme (menu key F8 if DEL is swallowed; DX12 required).
Needs testers: everything gameplay-side (below), co-op coexistence with `coop_trainer.dll`.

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
