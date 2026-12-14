#!/bin/bash
# Syntax/type-checks sources with clang-cl /Zs without overwriting florida.dll.
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
need_xwin
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
files=("$@")
[ ${#files[@]} -eq 0 ] && mapfile -t files < <(find "$ROOT/src" -name '*.c' ! -path "$ROOT/src/features/*/*")
VER=${FLORIDA_VERSION:-$(git -C "$ROOT" describe --tags --abbrev=0 2>/dev/null || echo "dev")}
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" /Zs \
  /I"$ROOT/src" /O2 /W4 /WX /MT /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -DFLORIDA_VERSION="\"$VER\"" \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "${files[@]}"
echo "check ok"
