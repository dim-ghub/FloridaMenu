# Shared settings for the scripts in tools/xbox and xbox/: sourced, not run.
# Reads config.env at the project root (see config.example.env); variables
# already set in the environment win over the file.
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
BUILD=$ROOT/xbox/build

if [ -f "$ROOT/config.env" ]; then
  # Keep anything the caller set explicitly.
  _keep=$(declare -p LARP_DIR XWIN_DIR STREAM_BUDGET 2>/dev/null || true)
  # shellcheck source=/dev/null
  . "$ROOT/config.env"
  eval "$_keep"
  unset _keep
fi
XWIN_DIR=${XWIN_DIR:-$HOME/.cache/cargo-xwin/xwin}
STREAM_BUDGET=${STREAM_BUDGET:-3977}

# need_larp: stop with a clear message if LARP_DIR isn't a usable larp checkout.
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

# need_xwin: stop with a clear message if the Windows headers aren't there.
need_xwin() {
  if [ ! -d "$XWIN_DIR/crt/include" ] || [ ! -d "$XWIN_DIR/sdk/include/um" ]; then
    echo "no Windows SDK headers in XWIN_DIR=$XWIN_DIR" >&2
    echo "build larp once (its linux/build.sh downloads them), or set XWIN_DIR in config.env" >&2
    exit 1
  fi
}

# The release folder larp runs from; its mods/ folder is where the menu goes.
larp_release() { echo "$LARP_DIR/target/x86_64-pc-windows-msvc/release"; }
