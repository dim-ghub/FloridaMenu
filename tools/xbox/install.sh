#!/bin/bash
# Builds the menu and puts it where larp loads mods from: larp's release
# folder gets a mods/ link to xbox/build, so every rebuild is picked up
# without copying. Safe to run again (for example after a fresh larp clone or
# `cargo clean`, which wipe that link).
#
#   tools/xbox/install.sh
set -euo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
need_larp

release=$(larp_release)
[ -f "$release/larp.exe" ] || { echo "no larp.exe in $release: build larp first (its linux/build.sh)"; exit 1; }

"$ROOT/xbox/build.sh"

mods=$release/mods
if [ -L "$mods" ]; then
  [ "$(readlink -f "$mods")" = "$(readlink -f "$BUILD")" ] || { echo "$mods links somewhere else ($(readlink "$mods")): remove it and run this again"; exit 1; }
  echo "already linked: $mods -> $BUILD"
elif [ -e "$mods" ]; then
  echo "$mods is a real folder (other mods?): put leonida.dll in it yourself, or move it aside and run this again"
  exit 1
else
  ln -s "$BUILD" "$mods"
  echo "linked $mods -> $BUILD"
fi
echo "start the game with larp as usual; the menu opens with F4 on the keyboard, or RB + D-pad right on a pad"
