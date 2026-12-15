# Tooling

## `tools/syncheck/`: the pre-build gate
- `check_changed.sh [base-rev] [extra.cpp...]`: checks every `.cpp` changed since `base-rev` (plus `.cpp` files that
  directly `#include` a changed header) with clang against mingw headers. It then compares the error set with the
  same files at `base-rev`. PASS = no new errors. The baseline itself has errors under mingw (MSVC-only APIs), so
  absolute counts mean nothing. Limitation: headers included indirectly (e.g. via `ModFramework.hpp`) aren't
  followed; pass the key TUs explicitly when you touch a widely included header
  (`src/Mods.cpp src/ModFramework.cpp` plus a few mods).
- `syncheck.sh <root> <out> files...`: the raw checker. `setup_shim.sh`: case-matching Windows header symlinks.
- New `.cpp` files (absent at `base-rev`) have no baseline: only errors located in the file itself count.
- It catches syntax, type and name errors. It does **not** catch link errors, MSVC/clang-cl-specific issues, or
  naked-asm problems. The real build is Kris's `build_tu8.bat`; read `build_log.txt` through the bridge when it fails.

## `tools/analysis/`: TU6 → TU8 binary matching (research scripts)
Written during session 1, under time pressure. They hard-code a scratch dir (`/home/claude/work`) and the input
names `tu6.exe`, `tu8.exe`, `tu6.img`, `tu8.img`. To rerun: copy them into a scratch dir, put the exes there, and fix
`sys.path`/paths as needed. Deps: `capstone numpy pefile ijson`.

Pipeline, in order:
1. `pe.py`: PE loader → flat mapped image (`load_img`, `.img` files), pattern → regex, `scan`, `build_pattern`.
2. `fnfeat.py`, `full_feats.py`, `table_feats.py`: per-function features from `.pdata` (normalised capstone
   tokens, hashes) → `tu6_full.pkl`, `tu8_full.pkl`, `*_table.pkl`. Multiprocess, a few minutes each.
3. `match.py`: unique exact-hash matching + call-graph propagation → `fmatch.pkl` (~107k TU6↔TU8 function pairs).
4. `targeted.py`, `run_targeted.py`: similarity matching for specific still-unmatched TU6 functions.
5. `sites.py`: helpers (`fn6`, `fn8`, `name8`, map `M`). `addrmap.py`/`align.py`: instruction-level alignment inside a
   matched function pair, `map_addr(tu6_addr) → tu8_addr`. `nbmap.py`: neighbourhood-based mapping fallback.
6. `cstrip.py`, `extract.py`: extract every live pattern from a source tree (comments and `#if 0` stripped) →
   `pats_v123c.json`, `pats_v124h.json`, `pats_v200.json`. `scan_all.py`, `scan6.py`: scan them in TU8/TU6 →
   `scan_tu8.tsv`, `broken_v123c.json`. `map124.py`: what 1.24h changed for TU7, per pattern.
7. `fuzzy.py`, `run_fuzzy.py`: fuzzy re-derivation by masking operands → `fuzzy_results.json`.
8. `classify.py` (→ `classified.json`), `ctxcheck.py`, `ctxsearch.py`, `ctxverify.py` (→ `ctx_regdiff.json`),
   `side.py`, `review.py`: per-site classification and context verification (wrong-site matches, register changes).
9. `port_engine.py`: per-site plan. Which offsets the code uses relative to each pattern, whether hook spans still
   cover whole instructions, `make_pattern(a8)` for a unique TU8 pattern → `port_plan.json`. `fixlib.py` applied the
   plan to the source (`auto_changes*.txt` is the record).
10. `statics.py`, `map_statics.py`, `ptrregion.py`, `find_mtable*.py`: hard-coded RVAs (code via the function map,
   `.data` slots via rip-relative xref voting) → `statics.json`, `statics_mapped.json`.
11. `dump_methods.py`: REFramework `il2cpp_dump.json` (from the game folder) → `tu8_methods.json` (`[rva, type,
   name+index]`, 341k methods), `tu8_fields.json` (instance field offsets), `tu8_types.json`.

## `tools/data/`
Results of the pipeline (small JSON/TSV) and the gzipped TU8 name tables. Not included: the exes, images and
pickles (regenerate; game binaries are never committed).

Quick lookups:
```python
import gzip, json
M = json.load(gzip.open('tools/data/tu8_methods.json.gz'))    # [[rva, type, name], ...] sorted by rva
[hex(a) for a, t, n in M if t == 'app.PlayerVergilPL' and n.startswith('checkAirTrick')]
F = json.load(gzip.open('tools/data/tu8_fields.json.gz'))     # {type: {field: offset}}
```

## Crash triage recipe
1. `re2_framework_log.txt`: exception code, RIP, registers, stack. Game frames are `DevilMayCry5.exe + rva`. Trainer
   frames appear as `sssiyan.dll + rva`, symbol name meaningless.
2. For a trainer frame: stage the built dll, find the containing function via `.pdata`, and identify it from the
   strings/format strings it references (a log message is usually enough).
3. For a game frame: disassemble the TU8 exe there; `tu8_methods` gives the managed method name if it's one.

## Reading a crash dump (`reframework_crash.dmp`)
`pip install minidump`. `MinidumpFile.parse(path)`: `exception.exception_records[0]` has the code, address and
`ThreadContext` (parse with `minidump.streams.ContextStream.CONTEXT`); `get_reader().get_buffered_reader()` reads the
saved stack (stay inside one memory segment). REFramework's dumps hold stacks and ~0x100 bytes around each thread's RIP,
not module data, so trainer statics are not in them; that's what `crash_report.txt` is for. Name game frames with
`tools/data/tu8_methods.json.gz` (bisect on the RVA). The built dll's detours can be found by their byte shape
(capstone over `.text`) to map the dll's own statics.
