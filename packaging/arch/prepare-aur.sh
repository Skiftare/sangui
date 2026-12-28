#!/usr/bin/env bash
# SPDX-License-Identifier: WTFPL
set -euo pipefail

# Generate a publishable PKGBUILD and .SRCINFO only after the release tag exists.
if (( $# != 2 )); then
  echo 'Usage: prepare-aur.sh /path/to/verified/sangui-0.0.1.tar.gz /path/to/aur-checkout' >&2
  exit 2
fi
here=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
archive=$(realpath -- "$1")
out=$(realpath -m -- "$2")
command -v makepkg >/dev/null || { echo 'Run on Arch/CachyOS with makepkg installed.' >&2; exit 1; }
[[ -f $archive ]]
[[ $(basename -- "$archive") == sangui-0.0.1.tar.gz ]] || {
  echo 'Expected the release tag source archive, not the pre-built binary.' >&2; exit 1;
}
# Fail if any local archive is unrelated or accidentally named like the release.
tar -tzf "$archive" | awk '$0 !~ /^sangui-0\.0\.1\// { bad=1 } END { exit bad || !NR }'
sha=$(sha256sum -- "$archive")
sha=${sha%% *}
[[ $sha =~ ^[0-9a-f]{64}$ ]]
mkdir -p -- "$out"
sed "s/@SOURCE_SHA256@/$sha/" "$here/PKGBUILD.in" > "$out/PKGBUILD"
install -m644 "$here/../../LICENSE" "$out/LICENSE"
(cd "$out"; makepkg --printsrcinfo > .SRCINFO)
printf 'Prepared %s/PKGBUILD, .SRCINFO and LICENSE with source SHA-256 %s\n' "$out" "$sha"
echo 'Verify the source archive, run makepkg --verifysource, build and run namcap before publishing.'
