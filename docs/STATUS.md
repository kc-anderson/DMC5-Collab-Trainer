# Status

_Last updated: 2026-12-15 (session 2)._ Update this file at the end of every working session.

## Where things stand
- The trainer **builds** (VS 2022 Build Tools + ClangCL, `build_tu8.bat`) and **loads** on TU8 with REFramework
  nightly `c79beac` on **DX12**. 152 of 153 mods initialise; only `AssetSwapper` (FileEditor) is disabled.
- No gameplay feature has been verified in game yet. Input is still being fixed (see open issues).

## Open issues (in priority order)
0. **Crash: Just Judgement Cut with Doppelganger.** Kris reproduced it on TU8.2 (2026-12-15 06:17 UTC). His relaunch
   overwrote both logs; only `reframework_crash.dmp` survived (REFramework replaces our unhandled-exception filter).
   Dump facts: execute AV at **RIP = 0**, stack balanced inside `app.PadInput.checkButton` (TU8 `+1A4BBA0`, called
   from `PadInput.update` `+1A4DE1B`; return address at rsp+0x28 = after `push rdi; sub rsp,20h`). Registers match
   the point right after `mov rax,[rdi+50h]; mov rcx,[rax+18h]` (rcx = 0) before GameInput's **press** (`+1A4BC30`) or
   **release** (`+1A4BCB0`) hook. So either the hook's jump into its MinHook relay, or the detour's final
   `jmp [press_jmp_ret]`/`jmp [release_jmp_ret]`, went to 0. `[rsp]` = 0x3C888889 (1/60f), i.e. a jmp, not a call.
   Ruled out statically: GameInput detours (balanced, flags preserved, correct RIP-relative operands in the built dll),
   overflow of GameInput's arrays into the jmp_ret statics (layout at dll `+6AF7F0..+6AFA20`, all writes bounded),
   DoppelWeaponSwitcher JJdC targets (`jne +38h` lands on the teleport hook `+455941`; call targets from rel32),
   jjdcaltcheck site (`+5A66F0` identical to the real TU6 site `+528BA2`). Runtime hook churn exists only in
   ControllerHook (startup) and a lazy BossVergilMoves hook. Options enabled in Kris's run: unknown
   (`DMC5_fw_config.ini` is 0 bytes, so nothing persists between launches; check why).
   **Second TU8.2 crash (06:40 UTC)**, same signature: RIP = 0, inside `app.PadInput.update` (`+1A4D480`, called from
   `PadManager.doUpdate` `+1F6824D`), where GameInput's clearhold/clearpress/clearrelease hooks sit (`+1A4D57E/58C/59A`).
   Both crashes are on GameInput's pad-input hooks. MinHook puts relays for exe hooks at `0x7FF628050xxx`, right below
   the exe; REFramework logs "Preallocated buffer: 7ff628060f80" next to it. Not in the dumps.
   **TU8.3 (debug)**: every launch crashed at startup. Cause 1: after a crash the game rewrites `dmc5config.ini` to
   `TargetPlatform=DirectX11`, and on DX11 `D3D11Hook::unhook()` dereferenced the never-created hooks (fixed in TU8.4).
   Cause 2 (first TU8.3 launch, still DX12): the new crash handler fired on REFramework's guarded startup probes of game
   code and listed hooks without the lock while the trainer thread was adding hooks (fixed in TU8.4).
   **TU8.4**: crash report (execute faults / faults outside modules / in sssiyan only), `[HookWatch]` once-a-second
   hook-chain verification logging the first change of any hook, 3 generations of trainer logs.
   **TU8.4 repro (07:34 UTC):** no crash report, no REFramework dump, no WER record (WER folder empty; read-only
   access granted), trainer log just stops. `[HookWatch]` saw no hook change before it (only the Steam-overlay hook
   that REFramework chains at startup). Consistent with the game hanging in our handler (GetModuleHandleEx /
   GetModuleFileName take the loader lock) rather than crashing. **TU8.5**: handler uses a module snapshot, no
   loader-lock calls, writes a one-line note first.
   **TU8.5 repro (08:03 UTC):** Kris: "the game freezes and pops up a crash error I have to click okay on after a
   few seconds". Again no report, no REFramework dump, no DevilMayCry5 WER entry; trainer log stops mid-frame.
   **Key finding (re-reading dump 1):** right below rsp sit r15..r8 in exactly the order GameInput's
   hold/press/release detours push them, values equal to the crash registers. So the detour ran, popped, and
   `jmp [X_jmp_ret]` read **0**. Dump 2 fits a clear* detour in PadInput.update doing the same. The hook chain was
   intact (HookWatch), no dll code writes those slots after install → something overwrites the trainer's
   GameInput statics (dll .data `+6AF7F0..+6AF830` in TU8.2's layout) within a frame. If it writes garbage instead of 0,
   the jump lands in game code, which TU8.4/8.5's handler ignored (explains the empty report).
   **TU8.6:** hardware write-watchpoints (DR0-DR3, every thread, TU8Debug `WatchJmpRet=1`) on
   hold/press/release/clearhold_jmp_ret; each write is logged with the writer's RIP and stack to `crash_report.txt`.
   The handler also records up to 3 game-code faults after startup. Next: Kris's TU8.6 repro, read the WRITE entries.
   Older note: the friend's report had every option off except Turbo.
0b. **Doppel weapon swap on recall** (TU8.6, untested). r14 test was register luck (see git log 2026-12-15). TU8.5's
   call-site hooks never installed (`generateDoppelGanger`/`comeBackDoppelGanger` missing from the Mod.hpp TU8 table;
   lesson: anything using `find_method_addr` needs its table entry, and the syntax gate can't see that). TU8.5 trace:
   the doppel's own setAction action ids are summon 47 `CreateDoppel`, recall 45 `ComeBackDoppel`, destroy 49
   `DestroyDoppel` (enum `app.PlayerVergilPL.Actions`). TU8.6 swaps when the doppel's action (esi) is 45..48; JJdC
   exclusion unchanged; no extra hooks.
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

**(2)+(3) Lua: next.** Research notes (session 2 subagent, not yet verified line by line) in the session-2 log below.
Key facts to verify before writing code:
- (Verified in 1.24h source: `LuaMod.hpp:24`, `Main.cpp:77`, `dependencies/lua` = 5.4.3.) 1.24's `LuaMod` does **not** run its own Lua VM: it asks REFramework for a script state through the plugin API
  (`API::get()->param()->functions->create_script_state()`, plugin API minor 5), then runs a statically linked
  Lua 5.4.3 + sol2 on REFramework's `lua_State`. That only works if REF's Lua build is ABI-compatible, and it needs
  the trainer to export `reframework_plugin_initialize` (ours doesn't use the plugin API at all; REF logs "sssiyan has
  no reframework_plugin_required_version"). Must check against REF nightly `c79beac`'s Lua version/struct layout.
- New hooks needing TU8 verification: NeoBalrog `8B 91 CC 18 00 00 48 85 C0 0F 84 81` (`mov edx,[rcx+18CCh]`),
  LuaDoppel `44 38 BF F0 17 00 00 75 5A` and `80 BA F0 17 00 00 00 48 8B BF` (pl0800 IsDoppel +0x17F0). 1.24 enables
  detours per mod; our FunctionHooks are always live, so those unconditional detours need a cheaton gate.
- `BreakerSwitcher.lua` looks up compiler-generated closure types `app.PlayerNero.<>c__DisplayClass1128_0/1130_0`
  at load; if TU8 renumbered them, the script aborts before its main hook. Check against the TU8 dump.
- HoldToMash: 1.24 comments out the native hook and moves the logic to Lua.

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
- **2026-12-15, session 2:** no JJC repro yet. Native 1.24h features ported (`172e3e4`..`ed3c654`). New CI check:
  absolute `[disp32]` data operands (scan of the `faabd1c` dll found 7, all a dead null branch in EnemyDataSettings'
  UI, fixed in the same push). Lua runtime research: notes above.
- **2026-12-14, session 1:** repo analysis, TU6/TU8 binary matching pipeline, 74 patterns re-derived, ~40 statics
  remapped, name-resolved hooks, soft-fail init, AOB cache verification, DX11 crash fix, boot-race fixes, input
  bisect. Repo created; history = upstream `6bd6dec` + port commits.
