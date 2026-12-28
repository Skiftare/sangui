#!/bin/sh
# Native C transport fixtures link the actual pure Blood policy, not a C clone.
# Additional self-contained Blood ABI source paths may follow the output path.
# --host includes renderer exports, which require native/host.c at link time.
set -eu
[ "$#" -ge 1 ] || { echo "usage: $0 OUTPUT [--host | BLOOD-SOURCE ...]" >&2; exit 2; }
out=$(realpath -m "$1"); shift
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$#" -eq 0 ] || [ "${1:-}" = --host ]; then
  host=${1:-}; set -- "$root/src/start_grid.blood" "$root/src/settings_policy.blood" "$root/src/taskbar_policy.blood" "$root/src/clipboard_policy.blood" "$root/src/host_policy.blood"
  if [ "$host" = --host ]; then set -- "$@" "$root/src/host_pages_paint.blood"; fi
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
mkdir "$work/src"
for f in "$@"; do cp -- "$f" "$work/src/"; done
cat >"$work/package.blood" <<'PACKAGE'
Package {
 name: "sangui"
 ffi: .Some { value: Ffi {
 symbols: ["sangui_*"]
 } }
}
PACKAGE
cd "$work"
blood build sangui --release --emit staticlib -o "$out"
