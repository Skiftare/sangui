#!/usr/bin/env bash
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
source "$root/install.sh"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home"
export PATH="$work/bin:$PATH"
mkdir -p "$HOME" "$work/bin"
sangui_os_id() { echo "$DISTRO"; }
id() { echo "${TEST_UID:-1000}"; }
for cmd in sudo pacman apt-get dnf clang pkg-config blood; do
    cat > "$work/bin/$cmd" <<'MOCK'
#!/usr/bin/env bash
set -eu
name=${0##*/}
printf '%s %s\n' "$name" "$*" >>"$HOME/calls"
case "$name" in
    sudo) ;;
    pkg-config) [[ $1 != --cflags ]] || echo '-I/usr/include/test-multiarch' ;;
    clang) [[ $1 == -I/usr/include/test-multiarch ]] ;;
    blood)
        if [[ $1 == build ]]; then
            [[ $BLOOD_TOOLCHAIN == 0.0.25 ]]
            if [[ ${TEST_FAIL:-0} == 1 ]]; then exit 7; fi
            if [[ -n ${BLOOD_CC:-} ]]; then "$BLOOD_CC" -v; fi
            printf '#!/bin/sh\n' > "${@: -1}"
        fi ;;
    *) exit 99 ;;
esac
MOCK
    chmod +x "$work/bin/$cmd"
done

[[ $(DISTRO=arch sangui_install --dry-run) == *'sudo pacman'* ]]
[[ $(DISTRO=debian sangui_install --dry-run) == *'sudo apt-get'* ]]
[[ $(DISTRO=fedora sangui_install --dry-run) == *'sudo dnf'* ]]
[[ ! -e $HOME/calls ]]
if DISTRO=unknown sangui_install --dry-run; then exit 1; fi
if DISTRO=arch TEST_UID=0 sangui_install; then exit 1; fi
DISTRO=arch sangui_install --help >/dev/null
if DISTRO=arch sangui_install <<< n; then exit 1; fi
[[ ! -e $HOME/calls ]]

mkdir -p "$HOME/.local/bin"
echo old >"$HOME/.local/bin/sangui"
if DISTRO=arch TEST_FAIL=1 sangui_install --skip-deps; then exit 1; fi
[[ $(cat "$HOME/.local/bin/sangui") == old ]]
DISTRO=debian sangui_install --skip-deps
[[ -x $HOME/.local/bin/sangui ]]
grep -q '^clang -I/usr/include/test-multiarch -v$' "$HOME/calls"
[[ -f $HOME/.local/share/applications/sangui.settings.desktop ]]
[[ -f $HOME/.local/share/applications/sangui.agent-hub.desktop ]]
[[ -f $HOME/.local/share/icons/hicolor/scalable/apps/sangui-settings.svg ]]
[[ -f $HOME/.local/share/icons/hicolor/scalable/apps/sangui-agent-hub.svg ]]
[[ -f $HOME/.local/share/sangui/wallpapers/pulse.jpg ]]
[[ -f $HOME/.local/share/sangui/wallpapers/pulse-angular.jpg ]]
! grep -q '^sudo ' "$HOME/calls"
DISTRO=arch sangui_install <<< y
grep -q '^sudo pacman -S --needed ' "$HOME/calls"
echo 'PASS: installer planning, refusal, package-manager confirmation, compiler failure and local assets'
