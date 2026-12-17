#!/bin/bash
# Builds build/florida.dll with clang-cl, llvm-rc, and lld-link against cargo-xwin.
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
need_xwin
for t in clang-cl llvm-rc llvm-lib lld-link; do command -v $t >/dev/null || { echo "$t not found: install LLVM (clang, lld)"; exit 1; }; done
src=$ROOT/src
lua_dir=$ROOT/third_party/lua
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
lib=(/libpath:"$XWIN_DIR/crt/lib/x86_64" /libpath:"$XWIN_DIR/sdk/lib/um/x86_64" /libpath:"$XWIN_DIR/sdk/lib/ucrt/x86_64")
VER=${FLORIDA_VERSION:-$(git -C "$ROOT" describe --tags --abbrev=0 2>/dev/null || echo "dev")}
{ printf '%s\n' --target=x86_64-pc-windows-msvc -fms-extensions -fms-compatibility -DWIN32_LEAN_AND_MEAN "-DFLORIDA_VERSION=\"$VER\""
  for d in crt/include sdk/include/ucrt sdk/include/um sdk/include/shared; do echo "-imsvc$XWIN_DIR/$d"; done
  echo "-I$src"; echo "-I$lua_dir"; echo "-include"; echo "core/platform.h"; } >"$ROOT/compile_flags.txt"
# Compile every .c in src/ except legacy fragments #included by features.c; sort by basename for determinism.
mapfile -t unity_inc < <(sed -n 's|^#include "\(.*\.c\)"|'"$src"'/features/\1|p' "$src/features/features.c")
mapfile -t units < <(
  find "$src" -name '*.c' -not -path "$src/platform/*" | while IFS= read -r f; do
    skip=0
    for u in "${unity_inc[@]}"; do [ "$f" = "$u" ] && { skip=1; break; }; done
    [ $skip -eq 0 ] && printf '%s\t%s\n' "${f##*/}" "$f"
  done | sort | cut -f2
)
mkdir -p "$BUILD/lua_obj"
if [ ! -f "$BUILD/lua.lib" ] || [ "$lua_dir/lua.h" -nt "$BUILD/lua.lib" ]; then
  (cd "$BUILD/lua_obj" && clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" /I"$lua_dir" /O2 /MT /c -w /D_CRT_SECURE_NO_WARNINGS "$lua_dir"/*.c && llvm-lib /nologo /out:"$BUILD/lua.lib" *.obj)
fi
cd "$BUILD"
llvm-rc /nologo /fo florida.res "$src/florida.rc"
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" -fuse-ld=lld-link \
  /I"$src" /I"$lua_dir" /FIcore/platform.h /O2 /W4 /WX /MT /LD /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -DFLORIDA_VERSION="\"$VER\"" \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "${units[@]}" florida.res lua.lib /Fe:florida.dll \
  /link "${lib[@]}" kernel32.lib user32.lib shell32.lib
echo "built $BUILD/florida.dll ($VER)"
