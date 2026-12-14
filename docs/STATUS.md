# Status

_Last updated: 2026-12-14 (session 1, evening)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **Controller: resolved on the current build.** Mode 0 (original 1.23ca behaviour) on build `6b2411c`: pad works.
   The pad-dead runs were all on early builds (before the boot-race/SDK fixes). The bisect table is kept in git
   history (`d1ae698`). `ControllerHookMode` stays as a switch.
2. **DEL still does nothing (polling build `6b2411c`).** Facts from the log: keyboard polling works (W/A/S/D, digits,
   Esc...). Esc fires the "Close Menu Key" bind, so the KeyBinder path works. Keyboard and mouse still reach the game,
   and the game's own DInput buffer now has keys (the SetCooperativeLevel re-set succeeded on the right window). But
   **no 0xD3 (DIK_DELETE) was ever produced**. Insert/End came out as 0x52/0x4F (numpad codes), i.e.
   `MapVirtualKey(MAPVK_VK_TO_VSC_EX)` dropped the E0 prefix. Fix (next build): explicit VK→DIK table for all extended
   keys, plus a `[TU8] poll: VK 0x.. down -> DIK 0x..` log. If VK 0x2E never appears when DEL is pressed, Windows
   never reports DEL as down to the process (check the keyboard/Fn layer).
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
