# Status

_Last updated: 2026-12-14 (session 1)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **Controller stops working when the trainer's ControllerHook is active.**
   - Bisect so far (via `TU8Debug.ini`, see WORKFLOW.md):
     | ControllerHook | DInputHook | Result |
     |---|---|---|
     | on | on | pad dead |
     | off | off | pad works |
     | off | on | pad works, DEL does nothing |
   - So the ControllerHook (hook on TU8 `DevilMayCry5.exe+0x27F8A30`, TU6 `+0x288CD10`, TU7 `+0x2891060`;
     same function, byte-identical body) is the cause. Diagnostics showed the detour receives real button data
     (`idx 0x10`, `ignoring=false`) and writes nothing back unless ignoring. Root cause not found yet.
   - Build pending test (commit `872ba33`): `ControllerHookMode` switch. `1` = call original only, `2` = feed trainer
     hotkeys but never modify pad data, `0` = normal. Also logs each trainer hotkey the controller fires
     (`[KeyBinder] controller fired '...'`). Next run: Mode 1. Pad dead in Mode 1 → the hook itself is the problem
     (then hook the caller thunk at `+0x27F92A0` instead, or move to a different input source). Pad OK in Mode 1
     → bisect Mode 2 vs 0, check the KeyBinder log for a hotkey firing that disables input.
2. **DEL (menu key) does nothing.** The trainer receives keyboard keys only from its DInput `GetDeviceState` hook.
   The same build logs every buffer size the game reads (`[DInputHook] game reads GetDeviceState size N`) and a
   10 s heartbeat (`[TU8] frame heartbeat ... last DInput keyboard read ...`). If the game never reads the keyboard
   through DInput on TU8, a `GetAsyncKeyState` polling fallback feeds the hotkeys (`[TU8] no DInput keyboard reads
   seen; polling...`). If the heartbeat itself is missing, the trainer's present hook isn't running each frame,
   which also means no UI.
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
