#!/bin/bash
# Runs the menu's self-test in the game with nobody at the pad: builds,
# starts the game under larp in a headless sway (headless.sh), waits for the
# script hook to tick, runs the tests, prints the results and quits.
#
#   tools/xbox/autotest.sh [tests...]      default: all
#   KEEP=1 tools/xbox/autotest.sh ...      leave the game running afterwards
#
# Tests are the names features.c knows (heal god clear never max stars ...).
set -uo pipefail
here=$(dirname "$(readlink -f "$0")")
. "$here/env.sh"
build=$BUILD
log=$build/leonida.log
tests=${*:-all}
hl=$here/headless.sh

"$hl" start >/dev/null || exit 1
cleanup() { rm -f "$build/leonida_test.txt"; [ -z "${KEEP:-}" ] && "$hl" stop >/dev/null; }
trap cleanup EXIT
"$hl" ingame 400 || exit 1
echo "in game; waiting 30 s for the world to settle"
sleep 30
"$hl" alive || { echo "GAME EXITED before tests started"; exit 1; }
echo "$tests" >"$build/leonida_test.txt"
end=$((SECONDS + ${TEST_TIMEOUT:-600}))
until grep -q "selftest: done" "$log"; do
  "$hl" alive || { echo "GAME EXITED during the tests"; break; }
  [ $SECONDS -ge $end ] && { echo "tests didn't finish in time"; break; }
  sleep 2
done
grep -aE "selftest: .* (PASS|FAIL)|selftest: done|exception" "$log"
"$hl" alive || grep -a -i -B2 -A6 "exception\|panic" "${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/leonida-headless/play.log" | head -20
exit 0
