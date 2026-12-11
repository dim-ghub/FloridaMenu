#!/bin/bash
# Runs the game with the mod in a headless sway (no window on the desktop,
# no sound) and gives commands to drive it.
#
#   tools/xbox/headless.sh start [MODE]   build, start sway + game (MODE: leonida_mode.txt, default full;
#                                         NOBUILD=1 runs the DLL already in xbox/build)
#   tools/xbox/headless.sh enter          hold Enter (gets past "press A")
#   tools/xbox/headless.sh key KEY [MS]   hold a key (Enter Esc Tab Back Space Shift Up Down Left Right, letters, digits)
#   tools/xbox/headless.sh shot FILE      screenshot of the headless output
#   tools/xbox/headless.sh ingame [SECS]  wait until the script hook ticks (presses Enter while waiting)
#   tools/xbox/headless.sh alive          exit 0 while the game runs
#   tools/xbox/headless.sh stop           quit game and sway
set -uo pipefail
. "$(dirname "$(readlink -f "$0")")/env.sh"
root=$ROOT
build=$BUILD
log=$build/leonida.log
state=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/leonida-headless
mkdir -p "$state"
[ -f "$state/wayland" ] && export WAYLAND_DISPLAY=$(cat "$state/wayland")

# Keys go through larp.c's LEONIDA_KEYS_FILE: held while named in the file,
# focus or not. Key names: Enter Esc Tab Back Space Shift Ctrl Alt Up Down
# Left Right F1..F12, letters, digits.
# (In $HOME: the Steam runtime's container doesn't show /run/user to the game.)
keys=$HOME/.cache/leonida-headless-keys
press() { echo "$1" >"$keys"; sleep "$(awk "BEGIN{print ${2:-150}/1000}")"; : >"$keys"; }

sway_pid() { cat "$state/sway.pid" 2>/dev/null; }
sway_up() { local p; p=$(sway_pid); [ -n "$p" ] && kill -0 "$p" 2>/dev/null; }
game_up() { pgrep -f 'larp\.exe' >/dev/null; }

case "${1:-}" in
start)
  sway_up && { echo "already running (headless.sh stop first)"; exit 1; }
  need_larp
  command -v sway >/dev/null || { echo "headless runs need sway (the Wayland compositor) installed"; exit 1; }
  [ -L "$(larp_release)/mods" ] || [ -e "$(larp_release)/mods/leonida.dll" ] || { echo "the menu isn't in larp's mods folder: run tools/xbox/install.sh first"; exit 1; }
  [ -n "${NOBUILD:-}" ] || "$root/xbox/build.sh" >/dev/null || { echo "build failed"; exit 1; }
  if [ -n "${2:-}" ]; then echo "$2" >"$build/leonida_mode.txt"; else rm -f "$build/leonida_mode.txt"; fi
  rm -f "$state/wayland" "$state/swaysock" "$state/play.log"
  : >"$keys"
  rm -f "$log" "$build/leonida_test.txt" "$build/leonida_keys.txt"
  # A Windows path: the mod reads it through Wine.
  wkeys="Z:$(printf %s "$keys" | tr / '\\')"
  # No sound: Wine's audio drivers off (it falls back to no device).
  cat >"$state/run-game.sh" <<G
#!/bin/bash
echo "\$SWAYSOCK" > "$state/swaysock"
echo "\$WAYLAND_DISPLAY" > "$state/wayland"
export LEONIDA_KEYS_FILE='$wkeys' LEONIDA_SETTINGS=0 WINEDLLOVERRIDES="winepulse.drv=d;winealsa.drv=d;wineoss.drv=d" LARP_DISPLAY_MODE=windowed
# Test runs spawn a lot: STREAM_BUDGET (config.env, default the game's own
# 3977 MB), not a lower one picked in larp's settings, which runs out mid-suite.
cd "$LARP_DIR" && exec ./linux/run.sh --no-tail -- --stream-budget $STREAM_BUDGET >"$state/play.log" 2>&1
G
  chmod +x "$state/run-game.sh"
  cat >"$state/sway.conf" <<C
output HEADLESS-1 resolution 1920x1080 position 0 0
default_border none
focus_follows_mouse no
exec $state/run-game.sh
C
  unset DISPLAY
  WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 setsid sway -c "$state/sway.conf" >"$state/sway.log" 2>&1 &
  echo $! >"$state/sway.pid"
  echo "started (sway pid $!)"
  ;;
enter) press Enter 300 ;;
key) press "$2" "${3:-150}" ;;
shot) grim "$2" ;;
alive) game_up ;;
ingame)
  end=$((SECONDS + ${2:-400}))
  until grep -q "features: first tick" "$log" 2>/dev/null; do
    [ $SECONDS -ge $end ] && { echo "no script tick in time"; exit 1; }
    sway_up || { echo "sway exited"; exit 1; }
    grep -q "input: filter called" "$log" 2>/dev/null && press Enter 300
    sleep 10
  done
  echo "in game"
  ;;
stop)
  if sway_up; then
    SWAYSOCK=$(cat "$state/swaysock" 2>/dev/null) swaymsg exit >/dev/null 2>&1
    end=$((SECONDS + 30)); while sway_up && [ $SECONDS -lt $end ]; do sleep 1; done
    sway_up && kill "$(sway_pid)"
  fi
  rm -f "$build/leonida_mode.txt" "$build/leonida_test.txt" "$build/leonida_keys.txt"
  # Wait for the game itself to end (it outlives sway for a while), then a
  # little more: a start right after a stop hangs at GPU init.
  end=$((SECONDS + 30)); while game_up && [ $SECONDS -lt $end ]; do sleep 1; done
  pkill -f 'larp\.exe'; pkill -f game_scarlett
  sleep 10
  echo stopped
  ;;
*) sed -n '2,12p' "$0"; exit 1 ;;
esac
