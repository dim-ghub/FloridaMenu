# Shared script settings (sourced). Environment variables override config.env.
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD=$ROOT/build

if [ -f "$ROOT/config.env" ]; then
  _keep=$(declare -p LARP_DIR XWIN_DIR STREAM_BUDGET PENGVIN_MODS 2>/dev/null || true)
  # shellcheck source=/dev/null
  . "$ROOT/config.env"
  eval "$_keep"
  unset _keep
fi
XWIN_DIR=${XWIN_DIR:-$HOME/.cache/cargo-xwin/xwin}
STREAM_BUDGET=${STREAM_BUDGET:-3977}

need_larp() {
  if [ -z "${LARP_DIR:-}" ]; then
    echo "LARP_DIR isn't set: copy config.example.env to config.env and set it to your larp checkout" >&2
    exit 1
  fi
  if [ ! -x "$LARP_DIR/linux/run.sh" ]; then
    echo "LARP_DIR=$LARP_DIR doesn't look like a larp checkout (no linux/run.sh there)" >&2
    exit 1
  fi
}

need_xwin() {
  if [ ! -d "$XWIN_DIR/crt/include" ] || [ ! -d "$XWIN_DIR/sdk/include/um" ]; then
    echo "no Windows SDK headers in XWIN_DIR=$XWIN_DIR" >&2
    echo "build larp once (its linux/build.sh downloads them), or set XWIN_DIR in config.env" >&2
    exit 1
  fi
}

larp_release() { echo "$LARP_DIR/target/x86_64-pc-windows-msvc/release"; }
