#!/bin/bash
# Runs headless in-game self-tests: scripts/autotest.sh [tests...] (default: all).
# Set KEEP=1 to leave the game running; TEST_TIMEOUT (s) overrides the wait limit.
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
