#!/bin/bash
# Builds build/pengvin/florida.so, Florida as a native Linux mod for PengVIn (ABI v1).
# Needs clang (or set CC) on x86-64 Linux; no Windows SDK.
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
CC=${CC:-clang}
command -v "$CC" >/dev/null || { echo "$CC not found: install clang, or set CC" >&2; exit 1; }
src=$ROOT/src
lua_dir=$ROOT/third_party/lua
out=$BUILD/pengvin
VER=${FLORIDA_VERSION:-$(git -C "$ROOT" describe --tags --abbrev=0 2>/dev/null || echo "dev")}
mkdir -p "$out/obj" "$out/lua_obj"

# Same units as the Windows build, less the Windows-only ones, plus the PengVIn platform layer.
mapfile -t unity_inc < <(sed -n 's|^#include "\(.*\.c\)"|'"$src"'/features/\1|p' "$src/features/features.c")
skip=("$src/florida.c" "$src/core/larp.c" "$src/debug/prof.c" "$src/debug/scan.c")
mapfile -t units < <(
  find "$src" -name '*.c' -not -path "$src/platform/*" | while IFS= read -r f; do
    s=0
    for u in "${unity_inc[@]}" "${skip[@]}"; do [ "$f" = "$u" ] && { s=1; break; }; done
    [ $s -eq 0 ] && printf '%s\t%s\n' "${f##*/}" "$f"
  done | sort | cut -f2
)
units+=("$src"/platform/pengvin/*.c)

common=(-std=gnu11 -O2 -g1 -fPIC -fvisibility=hidden -fno-strict-aliasing -pthread)
flags=("${common[@]}" -DFLORIDA_PENGVIN -D_GNU_SOURCE "-DFLORIDA_VERSION=\"$VER\"" "-DFLORIDA_SRC_DIR=\"$src\""
  -include core/platform.h -I"$src/platform/pengvin/include" -I"$src" -I"$lua_dir"
  -Wall -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-variable -Wno-unused-but-set-variable
  -Wno-format -Wno-pointer-sign -Wno-microsoft-anon-tag -Wno-unknown-pragmas -Werror=implicit-function-declaration
  -Werror=incompatible-pointer-types -Werror=int-conversion)

if [ ! -f "$out/lua.a" ] || [ "$lua_dir/lua.h" -nt "$out/lua.a" ]; then
  rm -f "$out"/lua_obj/*.o
  for f in "$lua_dir"/*.c; do
    "$CC" "${common[@]}" -DLUA_USE_LINUX -w -c "$f" -o "$out/lua_obj/$(basename "${f%.c}").o"
  done
  ar rcs "$out/lua.a" "$out"/lua_obj/*.o
fi

objs=()
for f in "${units[@]}"; do
  o=$out/obj/$(echo "${f#"$src"/}" | tr '/' '_').o
  "$CC" "${flags[@]}" -c "$f" -o "$o"
  objs+=("$o")
done
"$CC" -shared -o "$out/florida.so" "${objs[@]}" "$out/lua.a" -Wl,-z,defs,-z,now,-z,relro -lm -ldl -pthread
echo "built $out/florida.so ($VER)"
