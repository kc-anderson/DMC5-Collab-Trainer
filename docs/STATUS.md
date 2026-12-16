# Status

_Last updated: 2026-12-16 (session 2, TU8.8)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- Verified in game (Kris/friend): input, Dante style switching, JJC with Doppelganger (TU8.7), doppel recall weapon
  swap, Void/BP loading, Turbo, co-op DLL coexistence for loading. Everything else: see "Awaiting test" below.
- Last built/synced code rev: see WORKFLOW.md. Current build: `v1.23ca-TU8.8`.

## Open issues (in priority order)
00. **Crash: BP randomizer "Truly Random Palace" + Endless on loading a floor: fixed in TU8.8 (awaiting test).**
   BpStageJump's `randomstagestart` detour called `next_floor()` with rsp ≡ 0 mod 16 at callee entry (hook site in
   `BloodyPalaceManager.updateFloorInit` +3C01C8 has rsp 16-aligned; detour did `push rax; sub rsp,20h`). Endless is
   the only path that draws `std::mt19937` inside the hook; clang vectorises its twist and saves xmm6-8 with `movdqa
   [rsp+..]` → #GP. Detour now aligns rsp explicitly, keeps rcx/rdx/r8-r11/xmm0-5, writes the full dword. The MSVC
   1.23ca build probably didn't vectorise it, hence no upstream reports. PORTING rule 10.
0. **Crash: Just Judgement Cut with Doppelganger: fixed in TU8.7, confirmed by Kris and his friend.**
   DoppelWeaponSwitcher's JJdC detours call `judgementCutCancel` (+5C7750) and `comeBackDoppelGanger` (+5C7370)
   through targets that session 1 derived from the calls' rel32, but read *after* installing the hooks over those
   bytes (MinHook's jmp). TU8.6's crash report showed `doppelonlyjjdc_jmp_call` = MinHook relay page and
   `doppelonlyjjdcteleport_jmp_call` = +5C7448 (mid-function). The relay-page call ran other hooks' detours with a
   wrong context, ending in jumps to 0 (TU8.2 dumps) or bad reads (TU8.6). Same bug in FileEditor (costume-list
   jge) and HeavyDay (styleenable2 ja). All now read via `Mod::rel_target()` before hooking (guarded).
   Separate startup race fixed too: `install_hook_*` set the return slot after enabling the hook (TU8.6 startup crash).
   Diagnostics removed after use (Kris): doppel trace, write-watchpoints, HookWatch. Kept: `crash_report.txt` (only
   written on a fault), last three trainer logs. History of the hunt: git log 2026-12-15 and PORTING rules 7-8.
0a. ~~Friend: infinite loading into the Void/Bloody Palace~~ **Not the trainer.** Caused by model replacement mods
   (for another character) on his side; loads fine after removing them. Kris loads both with and without Co-op Trainer.
0b. **Doppel weapon swap on recall: working (Kris, TU8.6), by the doppel's action id** (45..48 ComeBackDoppel/
   CreateDoppel; the 1.23ca r14 test was TU6 register luck). Not 100% consistent: the swap copies Vergil's
   `currentWeaponS` at the doppel's setAction, which the game updates a few frames after the weapon switch input.
   Possible improvement: read the pending/next weapon instead (not investigated).
1. **REFramework menu didn't expand (one run on `bb8ac36`); not reproducible on the next launch.** Latent
   candidates if it comes back: the trainer re-creating its WndProc hook on swapchain reset can unhook REF; the trainer's
   `RE_TOGGLE_CURSOR` (WM_APP+1, `l_param=0`) is read by REF as the game's cursor state.
2. **Crash on Dante style switch: fixed (`bb8ac36`), confirmed by Kris.** Cause in PORTING-TU8.md rule 5.
3. Co-op Trainer 1.3.19 coexistence untested.
4. CI: `.github/workflows/build.yml` (from upstream) failed on every push (deprecated upload-artifact v2). Fixed to
   checkout/upload-artifact v4, Release, main only, artifact = sssiyan.dll. Deps are vendored, so `.gitmodules` is gone.
5. DX11 is not supported together with current REFramework (trainer's D3D11 hook refuses to stack on REF's vtable
   hook, so no crash but no UI; TU8.3 crashed there, fixed in TU8.4). Kris runs DX12. **The game switches itself to
   DX11 after a crash** (`dmc5config.ini` `TargetPlatform`); after every crash, check it before testing again.

## Ideas (not started)
- **Cavaliere – Pedal to the Metal** (Kris, 2026-12-15): a held, steerable Full Throttle ride that chains into
  Combo B on contact, plus Combo B chaining whenever it connects. Design and initial leads:
  `docs/ideas/PEDAL-TO-THE-METAL.md`. Optional mod, off by default; start after the port is stable.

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

## Feature port from 1.24h (Kris: "we want to be the ultimate trainer")
Work order: (1) native features, (2) Lua runtime + LuaMod base, (3) Lua mods. Keep 1.23ca's native
DoppelWeaponSwitcher as default; the Lua doppel weapons are a separate optional mod (1.24's broke switching for Kris).

**(1) Native features: done in session 2, build `TU8.2` (see Session log), untested in game.** Details and TU8
verification in `UPSTREAM-1.24-TRIAGE.md` ("Features ported"): Long Barrel charge multiplier, Turbo rework (menu
turbo), Enemy HP in Orbs continue address, Taunt Selector lists/dev names. "No One Takes Damage" needed nothing: 1.24h's
logic is identical to 1.23ca's (inside AllOrNothing's detour).

**(2)+(3) Lua: dropped (Kris, 2026-12-16: "whatever is the cheapest that gets the trainer fully working").**
The 1.24h Lua runtime would need REF plugin-API plumbing, a statically linked Lua 5.4.3 + sol2 on REF's state, and
TU8 checks of every script, for little gain: Doppelganger Weapons = same feature as the working native mod; Hold to
Mash and Breaker Switcher already exist natively in 1.23ca (V5 adds only "disable diagonal slots"; Lua HoldToMash adds
per-move sliders/activation type). Only **NeoBalrog** is new. Open question to Kris: port it later as a standalone
REF autorun script plus a small native toggle for its patch (`8B 91 CC 18 00 00 48 85 C0 0F 84 81`,
`mov edx,[rcx+18CCh]` → `mov edx,1`; verify on TU8 first), or drop it.

## Awaiting test (Kris)
- TU8.2 features: Long Barrel charge multiplier, Turbo menu speed / normal speed while paused, Taunt Selector + dev
  names, Enemy HP in Orbs.
- TU8.7: Asset Swapper costume list; HeavyDay (PvP styles) with the co-op DLL.
- Native Hold to Mash and Breaker Switcher on TU8.
- TU8.8: BP randomizer, Truly Random Palace + Endless.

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
- **2026-12-16, session 2 (cont.):** JJC fix confirmed. Friend's Void/BP infinite load = his model mods. Lua runtime
  dropped. BP Endless crash: misaligned stack in BpStageJump detour (TU8.8). Audit of all naked detours calling C++:
  DMC3JCE (can_execute/use_default_behaviour), JCENoMotivationLimit, LDK set_hitvfxstate also call with an odd
  alignment, but their callees are leaf checks of globals (no SSE spills), so left as upstream.
- **2026-12-15, session 2:** no JJC repro yet. Native 1.24h features ported (`172e3e4`..`ed3c654`). New CI check:
  absolute `[disp32]` data operands (scan of the `faabd1c` dll found 7, all a dead null branch in EnemyDataSettings'
  UI, fixed in the same push). Lua runtime research: notes above.
- **2026-12-14, session 1:** repo analysis, TU6/TU8 binary matching pipeline, 74 patterns re-derived, ~40 statics
  remapped, name-resolved hooks, soft-fail init, AOB cache verification, DX11 crash fix, boot-race fixes, input
  bisect. Repo created; history = upstream `6bd6dec` + port commits.
