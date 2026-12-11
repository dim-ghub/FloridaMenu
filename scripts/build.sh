#!/bin/bash
# Builds build/leonida.dll with clang-cl against the MSVC C runtime and
# Windows SDK that larp's own build downloads (cargo-xwin); XWIN_DIR in
# config.env if yours is elsewhere.
#
# Needs clang-cl, lld-link and llvm-rc (LLVM).
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
need_xwin
for t in clang-cl llvm-rc lld-link; do command -v $t >/dev/null || { echo "$t not found: install LLVM (clang, lld)"; exit 1; }; done
src=$ROOT/src
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
lib=(/libpath:"$XWIN_DIR/crt/lib/x86_64" /libpath:"$XWIN_DIR/sdk/lib/um/x86_64" /libpath:"$XWIN_DIR/sdk/lib/ucrt/x86_64")
# Editor flags (clangd reads compile_flags.txt): the same headers as the build.
{ printf '%s\n' --target=x86_64-pc-windows-msvc -fms-extensions -fms-compatibility -DWIN32_LEAN_AND_MEAN
  for d in crt/include sdk/include/ucrt sdk/include/um sdk/include/shared; do echo "-imsvc$XWIN_DIR/$d"; done
  echo "-I$src"; } >"$ROOT/compile_flags.txt"
# Every .c is its own unit except the feature pieces in src/features/*/,
# which src/features/features.c includes. Sorted by file name, so the DLL
# doesn't depend on which folder a file is in.
mapfile -t units < <(find "$src" -name '*.c' ! -path "$src/features/*/*" | awk -F/ '{print $NF"\t"$0}' | sort | cut -f2)
mkdir -p "$BUILD"
cd "$BUILD"
# anims.bin goes in as a resource (src/leonida.rc)
llvm-rc /nologo /fo leonida.res "$src/leonida.rc"
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" -fuse-ld=lld-link \
  /I"$src" /O2 /W4 /WX /MT /LD /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "${units[@]}" leonida.res /Fe:leonida.dll \
  /link "${lib[@]}" kernel32.lib user32.lib shell32.lib
echo "built $BUILD/leonida.dll"
