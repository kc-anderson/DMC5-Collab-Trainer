# Status

_Last updated: 2026-12-14 (session 1, evening)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
1. **Controller stops working when the trainer's ControllerHook processes input.**
   - Bisect so far (via `TU8Debug.ini`, see WORKFLOW.md):
     | ControllerHook | DInputHook | Result |
     |---|---|---|
     | on (mode 0) | on | pad dead |
     | off | off | pad works |
     | off | on | pad works, DEL does nothing |
     | on, **mode 1** (call original only) | on | pad works, DEL does nothing |
   - So installing the hook on TU8 `DevilMayCry5.exe+0x27F8A30` (TU6 `+0x288CD10`, TU7 `+0x2891060`; same
     function, byte-identical body) is fine. What kills the pad is the detour's processing after the original
     call: `on_gamepad_keys` → `KeyBinder::OnGamePadUpdate` (trainer hotkeys), or zeroing the pad when
     `m_is_ignoring_input` (diagnostics said that flag was false).
   - Next run: **mode 2** (hotkeys on, never modify pad data). The log names every hotkey the controller fires
     (`[KeyBinder] controller fired '...'`). Pad dead in mode 2 → a hotkey's action kills input, and the log names it.
     Pad alive in mode 2 → the zeroing path runs after all; instrument `ignore_input()` callers.
2. **DEL (menu key) does nothing.** Facts from the logs: the game reads the keyboard through DInput every frame
   (size 256, OK; the heartbeat shows the last read <20 ms ago), and the trainer's present hook runs every frame
   (~60 fps heartbeat). So keys reach `on_direct_input_keys`. Unknown: whether 0xD3 shows up in the buffer, whether
   the "Menu Key" bind fires, and whether the UI renders when `draw_ui` is true. Build after `872ba33` logs all three
   (`[TU8] key down DIK 0x..`, `[KeyBinder] keyboard fired '...'` / `pressed while binds are ignored`,
   `[TU8] Menu Key fired, draw_ui = ...`, `[TU8] UI draw_ui=... lists= vtx= display ...`).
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
