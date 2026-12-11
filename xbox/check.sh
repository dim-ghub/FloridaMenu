#!/bin/bash
# Compiles src/*.c with build.sh's flags but writes nothing (clang-cl /Zs):
# safe while the game runs off build/leonida.dll.  xbox/check.sh [files...]
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")
. "$here/../tools/xbox/env.sh"
need_xwin
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
files=("$@"); [ ${#files[@]} -eq 0 ] && files=("$here"/src/*.c)
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" /Zs \
  /I"$here/src" /O2 /W4 /WX /MT /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "${files[@]}"
echo "check ok"
