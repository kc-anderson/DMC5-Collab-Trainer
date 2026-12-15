#!/bin/bash
# Pre-build gate: syntax-check every translation unit touched since <base-rev> (default: HEAD, i.e. the
# working tree's uncommitted changes) and compare its clang error set with the same file at <base-rev>.
# Headers changed -> every .cpp that includes them (by file name) is checked too.
# Exit 0 = no new errors. Run from the repo root.
#
# usage: tools/syncheck/check_changed.sh [base-rev] [extra src/file.cpp ...]
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(git rev-parse --show-toplevel)"
BASE="${1:-HEAD}"; shift || true
cd "$ROOT"

changed=$( (git diff --name-only "$BASE" -- src; git ls-files --others --exclude-standard -- src) | sort -u)
tus=$(echo "$changed" | grep -E '\.cpp$' || true)
for h in $(echo "$changed" | grep -E '\.(hpp|h)$' || true); do
  b=$(basename "$h")
  tus="$tus
$(grep -rl --include=*.cpp -E "#include\s+[\"<]([^\">]*/)?$b[\">]" src || true)"
done
tus=$(printf '%s\n' $tus "$@" | grep -E '\.cpp$' | sort -u)
[ -z "$tus" ] && { echo "nothing to check"; exit 0; }
echo "checking $(echo "$tus" | wc -l) translation unit(s) against $BASE"

basedir=$(mktemp -d); newout=$(mktemp -d); baseout=$(mktemp -d)
git archive "$BASE" | tar -x -C "$basedir"
existing=""
for f in $tus; do [ -f "$basedir/$f" ] && existing="$existing $f"; done
"$HERE/syncheck.sh" "$basedir" "$baseout" $existing >/dev/null
"$HERE/syncheck.sh" "$ROOT" "$newout" $tus >/dev/null

norm() { grep 'error:' "$1" 2>/dev/null | sed -E "s#$2/##; s#:[0-9]+:[0-9]+:#:#" | sort -u; }
status=0
for f in $tus; do
  log=$(echo "$f" | tr '/' '_').log
  if [ -f "$basedir/$f" ]; then
    new=$(diff <(norm "$baseout/$log" "$basedir") <(norm "$newout/$log" "$ROOT") | grep '^>' || true)
  else
    # New file, no baseline: count only errors located in the file itself. Errors in shared headers are the
    # mingw baseline noise every TU has (and are checked through the existing TUs that include them).
    new=$(norm "$newout/$log" "$ROOT" | grep -F "$f:" | sed 's/^/> /' || true)
  fi
  if [ -n "$new" ]; then
    status=1; echo "NEW ERRORS in $f:"; echo "$new" | head -40
  else
    echo "ok  $f"
  fi
done
rm -rf "$basedir" "$newout" "$baseout"
[ $status -eq 0 ] && echo "PASS: no new errors" || echo "FAIL"
exit $status
