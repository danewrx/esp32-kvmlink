#!/usr/bin/env bash
# KVMLink installer. Downloads tools/flash.py and runs it, which flashes the latest release to a board over USB:
#   curl -fsSL https://kvmlink.dane.gg/install | bash
# Options for flash.py go after `bash -s --`, e.g. `... | bash -s -- --version v1.2.0`.
set -euo pipefail

# Everything lives in a function that is only called on the last line, so a download that is cut short never runs half a script.
main() {
  local url="https://raw.githubusercontent.com/danewrx/esp32-kvmlink/main/tools/flash.py"
  local dir="${KVMLINK_HOME:-$HOME/.kvmlink}"
  local py="" candidate

  command -v curl >/dev/null || { echo "KVMLink: curl is required." >&2; exit 1; }
  for candidate in python3 python; do
    if command -v "$candidate" >/dev/null && "$candidate" -c 'import sys; sys.exit(sys.version_info < (3, 12))' 2>/dev/null; then
      py=$candidate
      break
    fi
  done
  if [ -z "$py" ]; then
    echo "KVMLink: Python 3.12 or newer is required. Install it, for example with your package manager or https://www.python.org/downloads/, then run this again." >&2
    exit 1
  fi
  # The installer asks which serial port to use. When piped from curl, stdin is the script, so read answers from the terminal.
  if ! (: </dev/tty) 2>/dev/null; then
    echo "KVMLink: run this from an interactive terminal, because it asks which serial port to use." >&2
    exit 1
  fi

  mkdir -p "$dir"
  curl -fsSL "$url" -o "$dir/flash.py.part"
  mv "$dir/flash.py.part" "$dir/flash.py"
  exec "$py" "$dir/flash.py" "$@" </dev/tty
}

main "$@"
