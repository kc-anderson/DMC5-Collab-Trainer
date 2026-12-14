# DMC5 Collab Trainer: TU8 port of SSSiyan's v1.23ca

A port of the **SSSiyan Collaborative Cheat Trainer v1.23ca** (originally for Devil May Cry 5 TU6) to the current
Steam build of the game (**TU8**), running under current REFramework nightlies.

Upstream: [youwereeatenbyalid/dx11_mod_base](https://github.com/youwereeatenbyalid/dx11_mod_base) (MIT). Trainer authors:
The Hitchhiker, SSSiyan, Dr. Penguin, Lidemi, DeepDarkKapustka, VPZadov, The Darkness. This repo's history starts at
upstream commit `6bd6dec` (1.23ca); upstream branches are mirrored as `upstream/*`.

**Status: work in progress, not ready for general use.** See [docs/STATUS.md](docs/STATUS.md).

## Requirements
- Steam DMC5, TU8 (exe timestamp `0x6A8B9C06`). Other builds aren't supported.
- REFramework nightly (tested: `c79beac`), game set to **DirectX 12**.

## Build
Windows, VS 2022 (Build Tools fine) with "Desktop development with C++", "C++ Clang Compiler for Windows" and
"MSBuild support for LLVM (clang-cl) toolset". Run `build_tu8.bat`. Output: `build64\fluffymod\reframework\plugins\sssiyan.dll`.
(The script also assembles a test package and copies the dll into the author's game folder; adjust the paths at its end for yours.)

## Docs
- [CLAUDE.md](CLAUDE.md): rules for whoever (human or AI) works on this
- [docs/STATUS.md](docs/STATUS.md): current state, open issues, test plan
- [docs/WORKFLOW.md](docs/WORKFLOW.md): build/test/sync process, logs, debug switches
- [docs/PORTING-TU8.md](docs/PORTING-TU8.md): what changed between TU6 and TU8 and how each mod was adapted
- [docs/TOOLING.md](docs/TOOLING.md): syntax gate and binary-matching tools
- [docs/upstream-README.md](docs/upstream-README.md): upstream's original README
