#!/bin/bash
# Syntax/type-checks sources with clang-cl /Zs without overwriting florida.dll.
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
need_xwin
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
files=("$@")
if [ ${#files[@]} -eq 0 ]; then
  mapfile -t unity_inc < <(sed -n 's|^#include "\(.*\.c\)"|'"$ROOT"'/src/features/\1|p' "$ROOT/src/features/features.c")
  mapfile -t files < <(
    find "$ROOT/src" -name '*.c' -not -path "$ROOT/src/platform/*" | while IFS= read -r f; do
      skip=0
      for u in "${unity_inc[@]}"; do [ "$f" = "$u" ] && { skip=1; break; }; done
      [ $skip -eq 0 ] && echo "$f"
    done
  )
fi
VER=${FLORIDA_VERSION:-$(git -C "$ROOT" describe --tags --abbrev=0 2>/dev/null || echo "dev")}
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" /Zs \
  /I"$ROOT/src" /I"$ROOT/third_party/lua" /FIcore/platform.h /O2 /W4 /WX /MT /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -DFLORIDA_VERSION="\"$VER\"" \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "${files[@]}"
echo "check ok"
