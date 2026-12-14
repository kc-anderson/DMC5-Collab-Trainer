#!/bin/bash
# The source includes Windows headers with MSVC casing (Windows.h, DbgHelp.h, ...); mingw ships them
# lower-case. Create case-matching symlinks in tools/syncheck/shim (git-ignored).
HERE="$(cd "$(dirname "$0")" && pwd)"
MINGW=/usr/x86_64-w64-mingw32/include
if [ ! -f "$MINGW/windows.h" ]; then
  echo "mingw-w64 headers not found in $MINGW (apt-get install -y g++-mingw-w64-x86-64 clang)" >&2
  exit 1
fi
mkdir -p "$HERE/shim"
for pair in Windows.h:windows.h DbgHelp.h:dbghelp.h TlHelp32.h:tlhelp32.h XInput.h:xinput.h; do
  ln -sf "$MINGW/${pair#*:}" "$HERE/shim/${pair%%:*}"
done
echo "shim ready: $HERE/shim"
