# Status

_Last updated: 2026-12-14 (session 1, evening)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **Controller: inconclusive run on `c618f02`.** The pad didn't work, but the log has no pad device at all (the HID
   slot `idx 0x10` never appeared, only the empty slots 0x17/0x2f), and REFramework logged a device-arrival event
   (`Event 8000`) 8 s before the game closed. The pad was most likely not connected or awake when the game started.
   On `6b2411c` with the same mode 0 the pad worked. Asked Kris to confirm that the pad was on before launch.
2. **DEL: Windows never reports VK_DELETE as down to the game process.** In run `c618f02` the polling logged Esc
   (fired Close Menu Key) and Down (→ DIK 0xD0, the table works), but no VK 0x2E. Run `6b2411c` didn't either. So the
   key is swallowed before the process sees it (a remapper / low-level keyboard hook / Fn layer), or it wasn't pressed.
   No-rebuild test in place: `Collab Trainer\Configs\Keys.ini` with `KB: Menu Key=F8` (format: `KB: <bind name>=<key
   names, ", "-separated>`, names from `KeyBinder::SToDIK`). Asked Kris to try F8, and DEL in Notepad.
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
