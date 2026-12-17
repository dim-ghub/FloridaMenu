#!/bin/bash
# Builds florida.so and installs it as a package in PengVIn's mods folder, switched on.
# Needs PengVIn's unstable branch or newer (native mod ABI v1).
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
mods=${PENGVIN_MODS:-${XDG_DATA_HOME:-$HOME/.local/share}/PengVIn/mods}

"$ROOT/scripts/build_pengvin.sh"
VER=${FLORIDA_VERSION:-$(git -C "$ROOT" describe --tags --abbrev=0 2>/dev/null || echo "dev")}

pkg=$mods/florida
mkdir -p "$pkg" "$mods/.pengvin"
# A copy, not a link: PengVIn refuses libraries that resolve outside their package folder.
cp "$BUILD/pengvin/florida.so" "$pkg/florida.so.new" && mv -f "$pkg/florida.so.new" "$pkg/florida.so"
cat >"$pkg/mod.toml" <<TOML
name = "Florida"
version = "${VER#v}"
author = "Florida contributors"
description = "Mod menu (Leonida port + Kerosene additions). F4, or RB + D-pad right, opens it."
library = "florida.so"
TOML

# Switch it on in .pengvin/state.toml, keeping the other mods' switches.
state=$mods/.pengvin/state.toml
if [ ! -f "$state" ]; then
  printf '[enabled]\nflorida = true\n' >"$state"
elif grep -q '^florida *=' "$state"; then
  sed -i 's/^florida *=.*/florida = true/' "$state"
elif grep -q '^\[enabled\]' "$state"; then
  sed -i '/^\[enabled\]/a florida = true' "$state"
else
  printf '\n[enabled]\nflorida = true\n' >>"$state"
fi
echo "installed $pkg (switched on)"

cfg=${XDG_CONFIG_HOME:-$HOME/.config}/PengVIn/config.toml
if ! grep -qs "^mods *= *\"$mods\"" "$cfg"; then
  echo "PengVIn has to be pointed at $mods: pick it in the launcher's Mods tab,"
  echo "or set title.mods = \"$mods\" in $cfg, or run with --set title.mods=$mods"
fi
echo "Florida's log and settings: $mods/.pengvin/data/florida/"
