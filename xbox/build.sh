#!/bin/bash
# Builds build/leonida.dll with clang-cl against the MSVC C runtime and
# Windows SDK that larp's own build downloads (cargo-xwin); XWIN_DIR in
# config.env if yours is elsewhere.
#
# Needs clang-cl, lld-link and llvm-rc (LLVM).
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")
. "$here/../tools/xbox/env.sh"
need_xwin
for t in clang-cl llvm-rc lld-link; do command -v $t >/dev/null || { echo "$t not found: install LLVM (clang, lld)"; exit 1; }; done
inc=(-imsvc "$XWIN_DIR/crt/include" -imsvc "$XWIN_DIR/sdk/include/ucrt" -imsvc "$XWIN_DIR/sdk/include/um" -imsvc "$XWIN_DIR/sdk/include/shared")
lib=(/libpath:"$XWIN_DIR/crt/lib/x86_64" /libpath:"$XWIN_DIR/sdk/lib/um/x86_64" /libpath:"$XWIN_DIR/sdk/lib/ucrt/x86_64")
# Editor flags (clangd reads compile_flags.txt): the same headers as the build.
{ printf '%s\n' --target=x86_64-pc-windows-msvc -fms-extensions -fms-compatibility -DWIN32_LEAN_AND_MEAN
  for d in crt/include sdk/include/ucrt sdk/include/um sdk/include/shared; do echo "-imsvc$XWIN_DIR/$d"; done
  echo "-I$here/src"; } >"$here/compile_flags.txt"
mkdir -p "$here/build"
cd "$here/build"
# anims.bin goes in as a resource (src/leonida.rc)
llvm-rc /nologo /fo leonida.res "$here/src/leonida.rc"
# Only src/*.c: src/features/*.c are compiled through features.c.
clang-cl --target=x86_64-pc-windows-msvc "${inc[@]}" -fuse-ld=lld-link \
  /I"$here/src" /O2 /W4 /WX /MT /LD /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN \
  -Wno-unused-command-line-argument -Wno-unused-function -Wno-missing-field-initializers \
  "$here"/src/*.c leonida.res /Fe:leonida.dll \
  /link "${lib[@]}" kernel32.lib user32.lib shell32.lib
echo "built $here/build/leonida.dll"
