# Porting 1.23ca from TU6 to TU8: knowledge base

## Versions and provenance
| What | Identifier |
|---|---|
| Upstream repo | `github.com/youwereeatenbyalid/dx11_mod_base` (MIT, praydog's mod base) |
| 1.23ca | commit `6bd6dec` (branch `modwork`, 1 Apr 2023 20:46 UTC) + uncommitted local edits; shipped DLL built 21:03 UTC, version string `v1.23c`. Our root commit `af98fe2` = `6bd6dec` + those build-setup edits. |
| 1.24h (TU7) | `3aa32ee` on `tu6-backport`. Kris rejects it: broke Vergil air trick, doppel weapon switching; less stable spawner/swapper. |
| TU6 2.0.0 | `df6dd0e`…`38add59` (Dec 2026), `tu6-backport` HEAD, TU6-only, reworked D3D hooks (PointerHook/Detour.hpp). |
| Upstream branches | mirrored here as `upstream/*` branches. |
| Game TU6 | exe PE timestamp `0x618360C4` (2021-11-04) |
| Game TU8 (Kris's) | exe PE timestamp `0x6A8B9C06` (2026-08-24), extra `.bind` section, `.text` is plain and scannable |
| TU detection | bytes at RVA `0x1C0930F`; TU8 matches upstream's `tu8Bytes`. Upstream says TU8 "is not (and likely will never be) supported". |
| REFramework | Kris: nightly `c79beac`. The trainer vendors its own 2023 SDK (TDB 67) and does **not** use the plugin API (REF logs "sssiyan has no reframework_plugin_required_version function, skipping..."; it's still loaded as a plain module). |

## Architecture notes that matter for the port
- `sssiyan.dll` is loaded by REFramework's plugin loader as a normal module. It installs **its own** hooks:
  D3D11/D3D12 present, WndProc (WindowsMessageHook), DInput `GetDeviceState` (DInputHook), HID pad update
  (ControllerHook), and a main-loop hook (Coroutines, TU8 `+0x2526730`, same bytes as TU6).
- Mods: `src/mods/*`, registered in `src/Mods.cpp`. Lifecycle: `on_initialize` (trainer thread, at first present;
  patterns + hooks) → `on_sdk_init` (game thread via the Coroutines hook, once all `on_initialize` are done and
  `app.PadManager+0x60` padInput exists) → `on_frame` / `on_draw_ui` / config.
- Patterns: `m_patterns_cache->find_addr(base, "AA BB ? CC")` → `InitPatternsManager` → `AOBList.ini` cache →
  REFramework `utility::scan` over the whole module (first match wins; spaces stripped; each `?` = one byte).
  **Port change:** cached addresses are verified with `utility::scan(cached, 512, pattern)` and rescanned on mismatch
  (the shipped AOBList.ini holds 363 TU6 addresses).
- **Soft-fail** (port change): a mod whose `on_initialize` returns an error or throws is disabled, its hooks removed
  (FunctionHook owner registry), and it's shown as "[unavailable]" with the error as tooltip. Core mods
  (`GameplayStateTracker`, `InputSystem`, `PlayerTracker`) still abort the trainer.

## Rules
1. **No SDK/VM calls in `on_initialize`** (crash 2026-12-14: `find_method_definition` → managed `get_FullName` → VM
   stack scan on a non-VM thread → AV). Managed methods are resolved from the fixed table in `Mod.hpp`
   (`find_method_addr`, guarded by the PE timestamp, fallback to a byte pattern on any other build). New entries come
   from `tools/data/tu8_methods.json.gz` (`[rva, type, name+methodIndex]`).
2. Verify every re-derived pattern semantically (same function and instruction via the function map), not just by
   uniqueness. On TU8, old patterns for `PositionControllerAction.updatePosition`, `PlayerVergilPL.updateCommandType`,
   `ui3500GUI.doOnClosed` and others still matched once, **in the wrong function**.
3. Jump/call targets come from the instruction's rel8/rel32, not from separate patterns.
4. Detours written in naked `__asm` depend on register allocation; when TU8 codegen differs, rewrite the detour (see list).
5. **Naked-asm calls:** write `call SomeFunction` for a function and `call qword ptr [someVar]` only for a variable
   holding an address. Current clang-cl assembles `call qword ptr [SomeFunction]` as `call [abs32]` (`ff 14 25`):
   a read through a truncated absolute address that crashes as soon as the detour runs. The 1.23ca release DLL (older
   clang) had none. 37 sites in 13 files fixed in session 1 (crash: Dante style switch → `PlayerTracker` style detour).
   CI rejects any `ff 14 25`/`ff 24 25` in `.text` (`tools/ci/check_abs_calls.py`).
6. Hard-coded RVAs (statics) are a TU8-only build. Mark each with `// TU8 (TU6 0x...)`.
7. **Read displacements before hooking.** A rel8/rel32 read after `install_hook_*` at an overlapping site reads
   MinHook's jmp bytes (cause of the JJC+Doppelganger crash; also FileEditor and HeavyDay). Use `Mod::rel_target()`,
   which refuses if a registered hook already overlaps the bytes.
8. `install_hook_*` writes the return slot before enabling the hook (1.23ca did it after; startup race to 0).
9. A function used through `find_method_addr` needs its entry in the Mod.hpp TU8 table; the syntax gate can't tell.
10. **A naked detour that calls compiled C++ must align rsp to 16 at the call** (and give 32 bytes of shadow space,
   and keep the volatile registers the game still uses). Mid-function hook sites normally have rsp ≡ 0 mod 16, so the
   detour's pushes + `sub rsp` must total a multiple of 16; safest is `push rbp; mov rbp,rsp; ...; and rsp,-16`.
   Our clang build vectorises more than MSVC did (e.g. `std::mt19937` saves xmm6-8 with `movdqa`), so a misalignment
   that was harmless in 1.23ca can #GP now (BpStageJump Endless, TU8.8).

## Managed methods resolved by fixed TU8 RVA (`Mod.hpp` table)
| Type::Method | TU8 RVA |
|---|---|
| `List`1<app.EnemyManager.EnemyPrefabManager.EnemyPrefabInfo>::Add` | `0x2051030` |
| `app.ui3500GUI::doOnClosed` | `0x1269440` |
| `app.PlayerVergilPL::updateCommandType` | `0x46DD00` |
| `app.fsm2.player.pl0800.StartJudgementCutEnd::update` | `0x328720` |
| `app.EnemyManager::requestAddObject` | `0x18C4630` |
| `app.PlayerCameraController::RequestBossCamera` | `0xC0F7F0` |
| `app.player.pl0300.PlayerVergil::checkDevilTriggerCancel` | `0xA0ED70` |
| `app.player.pl0300.PlayerVergil::updateLockOnTargetOnEnemy` | `0xA00AC0` |
| `app.fsm2.player.PositionControllerAction::updatePosition` | `0x67CB00` |
| `app.PlayerVergilPL::checkAirTrick` | `0x5CBED0` |
| `app.fsm2.player.pl0800.TrickAction::getRange` | `0x1C1FBB0` |
| `app.ui2120GUI::setupCostumeList` | `0x380450` |
(The first one was also confirmed at runtime through the TDB before the table replaced the lookups.)

## Hard-coded statics remapped to TU8 (TU6 values in source comments)
GameFunctions: PlayerSetDT `0x16EBAB0`/`0x5B12C0`, PlayerCheckNormalJump `0x53B7F0`, RequestPlCameraShake `0xBD41D0`,
PrefabInstantiate `0x2482F0`/`0x972850`, GameModelSetAction `0x1193F30`/`0x5BD9E0`, PositionController `0x24EC40`
(setPos `0x121B420`, stopInternal `0x121A820`, restart `0x12189A0`, setSafePos `0x16828B0`), PlVergilDoppel
`0x5C61F0`/`0x5B2940`, GameModelRequestSetEffect (id `0x7DAA240`, killEfx `0x11A01A0`, requestEffect `0x119E1B0`),
CreateShell (set_Capacity `0x1C678B0`, createShell `0x1A23EC0`, shellMng `0x7D88F78`); PrefabFactory addRef `0x24AF360`,
release `0x24AFB40`; GameFunc add_ref `0x24AF360`; BossVergilMoves set_player `0xBDEAC0`; EndLvlHooks `0x233B6F0`;
LDK missionmanager/containernum `0x7DACC58` (enemygentype unused → 0); PlayerTracker playermanager `0x7D80390`;
DoppelWeaponSwitcher weaponresetparameter `0x7D17F78`; CheckpointPos `0x7D8B860`; DeepTurbo `0x7D7EAB0`;
AirMoves `0x1C091A5`, `0x1733138`, `0x1CDB057`, `0x1733CD8`, `0x12ABF88`; AllStartManual `0x2BA9B6F`;
Offsets STYLE_RANK `0x2086629`; JCENoMotivationLimit `0x1C0939D`; BossDanteSetup fallback `0x18AEE10`;
VergilTrickTrailsEfx fallback `0x118DB00`; ControllerHook `0x27F8A30` (TU6 `0x288CD10`, TU7 `0x2891060`; constant
`-0x942E0` shift of the HID code block vs TU6; locate with `E3 5D C3 CC×8 | 48 89 5C 24 08 48 89 6C 24 18`, +0x0B).
Full mapping evidence: `tools/data/statics_mapped.json`.

## Per-mod changes beyond plain pattern re-derivation
- ~74 patterns re-derived automatically (`tools/data/auto_changes*.txt`, lines annotated `// TU8: DevilMayCry5.exe+X`).
- **EntitySpeeds**: detour register rsi→rdi.
- **DeepTurbo**: detour rewritten (`mov [rsi+68h],r13d` / `[state],r13d` / `[rsi+6Ch],r12d`, len 8).
- **DanteInfIgnition** detour2: TU8 passes the flag in edx (`test edx,edx; setne al`, len 5, pattern at `+0xCB19A6`).
- **InfDT**: TU8 removed the hooked `minss`; now an `on_frame` that holds `app.Player+0x1110` devilTriggerGauge at `+0x1114` max.
- **BossDanteSetup** setWorkRate: exact TU8 body pattern (`0x7D7550`).
- **VergilDisableSDTAccumulate**: GameModel.isTag `0x11975D0`.
- **CameraSettings** addr6 (jne), **DanteDtNoActivationCost** (je), **DMC3JCE** jcePfbJneJmp, **HeavyDay**
  styleenable1/2 (je/ja; `styleenableend` pattern removed), **VergilInstantSDT** jmp_ja1, **DoppelWeaponSwitcher**
  JJdC call targets: from rel8/rel32.
- **DoppelWeaponSwitcher**: weapon class vtables (TU6 hard-coded .data slots, the reason 1.24 broke weapon
  switching on TU7) now come from `sdk::find_type_definition("app.WeaponYamatoPL" / "app.WeaponBeowulf" /
  "app.WeaponForceEdge")->managed_vt` in `on_sdk_init`. One-shot runtime check logs MATCH/NO MATCH against Vergil's
  equipped weapon. `fixparameter` hooks TU8 `0x1C06CF8` in `WeaponYamatoPL.createShell` (TU6 `0x1C0714C`, function `0x1C07070`).
  The function was matched through the six xrefs to the Yamato parameter type slot (TU6 `0x7DF03E0` ↔ TU8 `0x7D19560`, same
  order and same code shape). TU8 keeps the result in **r15** instead of r14, and the detour was changed to match.
  The first session-1 pick (`0x3287DE`, StartJudgementCutEnd.update) had the same instruction pair in the wrong function. Two patterns contained stray tab characters (now stripped).
- **EnemyFixes**: `cerberusThunderWave` hooked again. TU6 hooked `maxss xmm0,[rdi+24]` in `Em5700.generateThunderWave`.
  TU8 computes the same max as `movss xmm0,[rdi+24]; comiss xmm1,xmm0; ... cmovbe` (height in xmm1), so the hook is at
  `+0xFEE04B` (8 bytes) and the cheat path sets both xmm0 and xmm1 to `Character.groundPos.y` (`+0x3E4`, offset unchanged).
- **DeepTurbo** (session 2): replaced by the 1.24h design, a single hook on `mulss xmm1,[rbx+388h]` at `+24B8465`.
  The session-1 detour rewrite for the old `[rsi+68h]` site is gone with that site.
- **DisplayEnemyHPInOrbs** (session 2): `jmp_cont` from the rel8 of the overwritten `jmp short` (= addr+7, `+249859C`).
- **ChargeChecker** (session 2): Long Barrel branch reads `PlayerTracker::danteweapon` (= `PlayerDante+0x18B0`
  `currentWeaponS`, verified in the TU8 field table; enum `app.PlayerDante.WeaponS` read from `il2cpp_dump.json`).
- **SpardaWorkshop** enemy placer `0x1B9B852-3`; DanteSDTRework addr8; DanteSDTRegen; NoScreenShake; VergilAirTrick speedAcc.
- **AssetSwapper / FileEditor** (ported end of session 1, untested): `setupCostumeList` hook from the method table
  (`0x380450`, new prologue). scroll_list at `0x37FBF1` in `updateCostumeList` (r15→r14; the 1.23ca detour's 8-byte
  `mov [r15], rax` corrected to the game's dword store). costume_list at `0x380537` in `setupCostumeList` (list
  rdx→rcx, ui2120GUI r13→r14; jge target from rel8). file_loader / ui_costume_name / decideConfirm unchanged.
  ui2120GUI field offsets (0xCC, 0xE0, 0xE8) are identical on TU8.

## Infrastructure fixes
- **D3D11Hook** refuses to inline-hook Present/ResizeBuffers outside `dxgi.dll`. REFramework installs vtable hooks
  whose targets live in its own module; inline-hooking those crashed with "present failed 0x80070057" on DX11.
- **Boot races:** `on_sdk_init` waits for `m_all_initialized` + PadManager padInput, with a single-entry CAS
  (crash at `sssiyan+0x25D925`: null typedef in `get_object_method` from `InputSystem::on_sdk_init` while
  `VM::update_pointers` ran on another thread). `InputSystem::on_sdk_init` null-checks `PadManager+0x60`.
- No SDK calls in `on_initialize` (rule 1).
- Input diagnostics + keyboard polling fallback: see STATUS.md.

## HID / input facts (TU8)
- ControllerHook target `0x27F8A30` is a "find-or-create device for slot, then update" function, reached only
  through the lambda thunk `0x27F92A0` (`mov r9d,[r9]; add rcx,8; mov r8d,[r8]; jmp 0x27F8A30`). If `*rdx == 0` it
  creates the device via vcall `+0xB0` and stores it to `*rdx`. Returns void. Body byte-identical to TU6.
- `dmc5::HIDGamePadDevice` (`src/sdk/DMC5.hpp`): buttons `+0x120`, down `+0x124`, up `+0x128`, triggers `+0x170/+0x174`.
  The diagnostic log showed sensible values at `idx 0x10` on TU8.
- `app.PadManager +0x60` = padInput; `app.HIDManager +0x54` = input mode.
