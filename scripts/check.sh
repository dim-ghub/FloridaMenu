#!/bin/bash
# Compiles the sources with build.sh's flags but writes nothing (clang-cl /Zs):
# safe while the game runs off build/leonida.dll.  scripts/check.sh [files...]
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
need_xwin
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
files=("$@")
# Default: every unit build.sh compiles (feature pieces go through features.c).
[ ${#files[@]} -eq 0 ] && mapfile -t files < <(find "$ROOT/src" -name '*.c' ! -path "$ROOT/src/features/*/*")
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" /Zs \
  /I"$ROOT/src" /O2 /W4 /WX /MT /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "${files[@]}"
echo "check ok"
