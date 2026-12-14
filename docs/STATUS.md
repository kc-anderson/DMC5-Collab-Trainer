# Status

_Last updated: 2026-12-14 (session 1, evening)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **Controller died with the ControllerHook active (original 1.23ca behaviour, "mode 0").**
   | ControllerHook | DInputHook | Result |
   |---|---|---|
   | on (mode 0) | on | pad dead (early builds, before the boot-race/SDK fixes) |
   | off | off | pad works |
   | off | on | pad works |
   | on, mode 1 (original only) | on | pad works |
   | on, mode 2 (hotkeys, never write pad data) | on | pad works; no controller hotkey fired; `ignoring` always false |
   Mode 0 differs from mode 2 only by zeroing the pad while `m_is_ignoring_input`, which the log never showed true.
   The pad-dead runs were all on early builds, so the cause may already be gone. Next run: **mode 0** on the current
   build. If the pad dies, the `[ControllerHook] ... ignoring` lines show whether zeroing happened.
2. **DEL did nothing: root cause found.** On TU8 the game's DInput keyboard buffer stays empty while keys are
   pressed (log: zero key-downs over a minute of pressing DEL; only LWin while alt-tabbing). The trainer took its
   hotkeys from that buffer. Fix (after `d1ae698`): hotkeys come from `GetAsyncKeyState` polling once per frame while a
   window of the game process is in the foreground; DInputHook only blocks the game's keyboard while the menu is
   focused (menu-key test also uses the polled state). Diagnostics: `[DInputHook] keyboard device ...
   SetCooperativeLevel(...)` result, whether the game buffer ever has a key down, and the window/foreground facts in
   the heartbeat. Open question: the trainer re-sets the game keyboard's cooperative level to
   `FOREGROUND|NONEXCLUSIVE` on its window (1.23ca behaviour). If that window is wrong, it would explain the empty buffer
   and could break keyboard gameplay. Check the log, and ask Kris whether keyboard gameplay still works.
3. Co-op Trainer 1.3.19 coexistence untested.
4. DX11 is not supported together with current REFramework (trainer's D3D11 hook refuses to stack on REF's vtable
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
