# Workflow: from this repo to a test on Kris's PC

## The two machines
- **Cloud container** (where you run): clone of this repo, analysis tools, syntax check. No Windows, no game.
- **Kris's Windows PC**, reached through the device bridge (`mcp__remote-devices__*` tools). Two folders are
  connected and mounted in `device_bash` under `$HOME/mnt/`:
  | Bridge name | Windows path | Contents |
  |---|---|---|
  | `Claude` | `%USERPROFILE%\Desktop\Claude` | build folder, original trainer package, TU6 reference exe |
  | `Devil May Cry 5` | `C:\Steam\steamapps\common\Devil May Cry 5` | the game, REFramework, installed trainer, logs |

  `device_stage_files` / `device_commit_files` take the **Windows** path; `device_bash` uses
  `$HOME/mnt/<bridge name>/...`. Deleting in connected folders is blocked unless Kris grants it, and git inside
  them fails on lock files, so **the build folder is not a git checkout**.

## Folders on the PC (under Desktop\Claude)
- `DMC5 Trainer TU8 port\`: the source tree Kris builds. A plain copy of this repo's tree (no `.git`).
  `build_tu8.bat` is the build entry point (also in this repo's root).
- `DMC5 Trainer\`: the original 1.23ca Fluffy Mod Manager package (reference; don't modify).
- `DMC5 Trainer TU8 test\`: the test package `build_tu8.bat` assembles (1.23ca package + new dll, no AOBList.ini).
- `DMC5 TU6 ref\DevilMayCry5.exe`: TU6 exe, offline reference only (from `download_depot 601150 601152 7701533325487627862`).

## Getting changes onto the PC
1. Commit in the container. Run `tools/syncheck/check_changed.sh <rev Kris last built>`; it must print PASS.
2. `git diff <last-synced-rev> HEAD > /mnt/user-data/outputs/tuN.patch` (wait ~5 s after writing before committing it).
3. `device_commit_files` the patch into the build folder (a new file name each time: the bridge refuses to
   overwrite a file it hasn't staged in this chat).
4. In `device_bash`: copy only the touched files into a scratch dir in `$HOME`, `patch -p1`, then
   `cat` each result back over the file in the build folder (no rm/mv needed). New files: commit them under a new
   name and `cat` them into place.
5. Verify with `sha1sum` on both sides. Only then tell Kris to build.

Last synced rev: **`95b8b86`** (2026-12-15, `tu8_21.patch`, v1.23ca-TU8.6). Sync now uses `git apply` of `git diff --binary`
(handles new files) in a scratch git dir on the PC, then `cat` back. The build folder holds only build inputs (no `docs/`,
`tools/`; its `.github/` copy is stale and unused), so diff with `-- src build_tu8.bat package CMakeLists.txt dependencies`.

## CI
`.github/workflows/build.yml` compiles and links the dll on GitHub's Windows runner for every push to `main` that
touches code (docs/tools-only pushes are skipped). It's a real build, unlike the container syntax check. Check it with
`gh run list -R kc-anderson/DMC5-Collab-Trainer` before asking Kris to build. The dll is uploaded as an artifact
(`sssiyan-<sha>`). First green run: `c618f02`.

## Building (Kris runs it)
`build_tu8.bat` (double-click): vswhere → VS instance with MSVC x64 + `VC.Llvm.Clang` → VsDevCmd →
`cmake -G "Visual Studio 17 2022" -A x64 -T ClangCL -DDEVELOPER_MODE=OFF` → Release build →
`build64\fluffymod\reframework\plugins\sssiyan.dll`. Then it assembles `DMC5 Trainer TU8 test\` and **copies the dll
straight into the game's `reframework\plugins\`**. Output: `build_log.txt` (full) and `build_status.txt` (one line),
which you can read through the bridge. Needs VS 2022 Build Tools with "Desktop development with C++",
"C++ Clang Compiler for Windows" and "MSBuild support for LLVM (clang-cl) toolset".

## Game folder state (Kris's PC)
- Steam DMC5 TU8 (`DevilMayCry5.exe` PE timestamp `0x6A8B9C06`).
- REFramework nightly `c79beac` (`dinput8.dll`). `openvr_api.dll`/`openxr_loader.dll` were moved out (stops SteamVR launching).
- `dmc5config.ini`: `TargetPlatform=DirectX12` (required, see STATUS.md). The game resets it to DirectX11 after a crash;
  it's outside the folders Claude may edit, so Kris switches it back.
- `reframework\plugins\sssiyan.dll`: this trainer. `coop_trainer.dll` (Co-op Trainer 1.3.19): Kris moves it in/out for tests.
- `reframework\autorun\dante_power_chord.lua` + `reframework\data\dante_power_chord.json`: Kris's own mod. **Don't touch.**
- `Collab Trainer\Configs\`: `AOBList.ini` (pattern address cache; verified at load, stale entries are rescanned),
  `DMC5_fw_config.ini` (trainer settings, currently empty), `TU8Debug.ini` (below).
- `il2cpp_dump.json` (REFramework type dump of TU8) was produced there; `tools/data/tu8_*.json.gz` were derived from it.

## Logs (read them yourself through the bridge)
- `WER` (read-only, `C:\ProgramData\Microsoft\Windows\WER`): Windows Error Reporting records. Granted in session 2 for
  crashes that leave nothing else; it was empty for the TU8.4 repro.
- `Collab Trainer\Log\DMC5_collab_trainer_log.txt`: trainer log, overwritten each launch, flushed per line.
  Large (it lists every type at startup). Grep for `[TU8]`, `TU8Debug`, `Hook`, `error`, `failed`.
- `Collab Trainer\Log\DMC5_collab_trainer_log.prev.txt`, `.prev2.txt`, `.prev3.txt` (since TU8.4): the last three
  launches' trainer logs. `[HookWatch]` lines report hooks whose jump chain changed. Kris often
  relaunches right after a crash, which used to wipe the crash run's log.
- `Collab Trainer\Log\crash_report.txt` (since TU8.3, append-only): written by the trainer's vectored handler on
  faults outside normal flow (jump into non-module/NX memory, fault in sssiyan.dll). First-chance: an entry doesn't
  prove the process died (check the logs for what happened next).
  Registers, annotated stack, watched values, and every hook's site bytes / relay destination / return slot.
- `re2_framework_log.txt` (+ `.prev`): REFramework log. On a crash it has the exception, registers and a symbolised
  stack (frames in `sssiyan.dll` show as `DirectInput8Create + off`: the module has no exports, so the offset is the
  RVA). `reframework_crash.dmp` is written next to it.
- Mapping a `sssiyan.dll + RVA` frame: stage `build64\fluffymod\reframework\plugins\sssiyan.dll`, find the function via
  `.pdata` and the format strings it references (pefile + capstone). No PDB is produced in Release.

## Runtime debug switches: `Collab Trainer\Configs\TU8Debug.ini`
Read at startup (absolute path next to the exe). Example in `tools/TU8Debug.ini.example`. You can edit it through the
bridge between Kris's test runs, so bisect steps need no rebuild.
| Key | Meaning |
|---|---|
| `DisableControllerHook=1` | don't install the HID pad hook (trainer gamepad hotkeys stop) |
| `ControllerHookMode=0/1/2` | 0 normal, 1 call the game function only, 2 hotkeys but never modify pad data |
| `DisableDInputHook=1` | don't install the DInput `GetDeviceState` hook (keyboard hotkeys come from the polling fallback) |
| `Verbose=1` | input/UI diagnostics (`[ControllerHook]`, `[DInputHook]`, `[KeyBinder]`, `[TU8] poll/key down/UI/heartbeat`). Off by default since `TU8.1`. |
| `WatchJmpRet=1` | (TU8.6) hardware write-watchpoints on GameInput's hold/press/release/clearhold return slots; writes logged to `crash_report.txt` |
| `SkipMods=A,B` | don't initialise these mods (names as in the log). Skipping core mods (InputSystem, PlayerTracker, GameplayStateTracker) may crash the game. |

## Test protocol with Kris
One variable per run. Tell him exactly what to do (build or not, which dll in plugins, what to press), and what each
outcome would mean. After the run, read both logs before replying.

## Container setup for a fresh session
```
git clone https://github.com/kc-anderson/dmc5-collab-trainer && cd dmc5-collab-trainer
apt-get install -y clang g++-mingw-w64-x86-64      # syntax check
pip install --break-system-packages capstone numpy pefile ijson   # analysis tools
tools/syncheck/setup_shim.sh
```
For binary analysis, stage the exes from the PC (`DevilMayCry5.exe` from the game folder, TU6 from `DMC5 TU6 ref`), about 130 MB each.
