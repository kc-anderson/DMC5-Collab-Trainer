#!/bin/bash
# Syntax-check translation units against mingw-w64 headers with clang (an approximation of the
# real MSVC/clang-cl build). The baseline tree also produces errors under mingw, so a result means
# nothing on its own: compare against the same files at a known-good revision (check_changed.sh does that).
#
# usage: syncheck.sh <srcroot> <outdir> src/file.cpp...
# prints "<error count> <file>" per file; full clang output in <outdir>/<file_with_underscores>.log
# needs: clang++ (>= 15), mingw-w64 headers (apt: g++-mingw-w64-x86-64); run setup_shim.sh once first.
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT=$1; OUT=$2; shift 2
SHIM="$HERE/shim"
if [ ! -e "$SHIM/Windows.h" ]; then "$HERE/setup_shim.sh" >/dev/null || exit 1; fi
mkdir -p "$OUT"
cfg=$(mktemp -d)
cat > "$cfg/Config.hpp" <<'EOF'
#define LOG_FILENAME "Collab Trainer/Log/DMC5_collab_trainer_log.txt"
#define LOG_ENTRY "DMC5 Collab Trainer entry"
#define CONFIG_FILENAME "Collab Trainer/Configs/DMC5_fw_config.ini"
#define KEYBIND_CONFIG_FILENAME "Collab Trainer/Configs/Keys.ini"
#define AOB_LIST_FILENAME "Collab Trainer/Configs/AOBList.ini"
#define GIT_HASH "check"
#define GIT_DATE "check"
EOF
ln -s "$ROOT/src/mods" "$cfg/Mods"
for f in "$@"; do
  o="$OUT/$(echo "$f" | tr '/' '_').log"
  clang++ -fsyntax-only --target=x86_64-w64-mingw32 -std=c++20 -fms-extensions -fasm-blocks \
    -fdelayed-template-parsing -Wno-everything -DDMC5 -DNOMINMAX -DWIN32_LEAN_AND_MEAN_ -D_WIN64 \
    -I"$cfg" -I"$SHIM" -include "$HERE/msvc_shim.h" -I"$ROOT/src" -I"$ROOT/dependencies" -I"$ROOT/dependencies/imgui" \
    -I"$ROOT/dependencies/minhook/include" -I"$ROOT/dependencies/spdlog/include" -I"$ROOT/dependencies/glm" \
    -I"$ROOT/dependencies/JsonStthm" -I"$ROOT/dependencies/reframework/shared" -I"$ROOT/dependencies/reframework/include" \
    -ferror-limit=200 "$ROOT/$f" > "$o" 2>&1
  echo "$(grep -c 'error:' "$o") $f"
done
rm -rf "$cfg"
