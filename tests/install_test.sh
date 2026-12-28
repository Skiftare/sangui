#!/usr/bin/env bash
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
source "$root/install.sh"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home"
unset XDG_DATA_HOME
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
# Exercise the review's failures in fresh disposable destinations.
export HOME="$work/conflicts"
mkdir -p "$HOME/.local/bin/sangui"
if DISTRO=arch sangui_install --skip-deps; then exit 1; fi
[[ ! -e $HOME/.local/bin/sangui/sangui && ! -e $HOME/calls ]]
rmdir "$HOME/.local/bin/sangui"
echo original-binary >"$HOME/.local/bin/sangui"
chmod 755 "$HOME/.local/bin/sangui"
export XDG_DATA_HOME="$work/data with spaces"
mkdir -p "$XDG_DATA_HOME/applications/sangui.agent-hub.desktop"
if DISTRO=arch sangui_install --skip-deps; then exit 1; fi
[[ $(cat "$HOME/.local/bin/sangui") == original-binary && ! -e $HOME/calls ]]
rmdir "$XDG_DATA_HOME/applications/sangui.agent-hub.desktop"
echo untouched >"$work/link-target"
ln -s "$work/link-target" "$XDG_DATA_HOME/applications/sangui.agent-hub.desktop"
if DISTRO=arch sangui_install --skip-deps; then exit 1; fi
[[ -L $XDG_DATA_HOME/applications/sangui.agent-hub.desktop && $(cat "$work/link-target") == untouched ]]
unlink "$XDG_DATA_HOME/applications/sangui.agent-hub.desktop"
if DISTRO=arch XDG_DATA_HOME=relative sangui_install --skip-deps; then exit 1; fi
[[ ! -e $HOME/calls ]]

# Stage failure must not replace anything. Publication failures after several
# renames must restore old files, remove newly published files, and retain the
# old executable. Mock only the chosen file operation; no real sudo is used.
echo old-settings >"$XDG_DATA_HOME/applications/sangui.settings.desktop"
chmod 600 "$XDG_DATA_HOME/applications/sangui.settings.desktop"
install() {
    if [[ ${FAIL_STAGE:-0} == 1 && $* == *assets/pulse.jpg* ]]; then return 42; fi
    command install "$@"
}
mv() {
    if [[ ${FAIL_PUBLISH:-0} == 1 && ${@: -2:1} == */new &&
        ${@: -1} == "$XDG_DATA_HOME/sangui/wallpapers/pulse-angular.jpg" ]]; then return 43; fi
    if [[ ${FAIL_BINARY:-0} == 1 && ${@: -2:1} == */new &&
        ${@: -1} == "$HOME/.local/bin/sangui" ]]; then return 44; fi
    command mv "$@"
}
assert_restored() {
    [[ $(cat "$HOME/.local/bin/sangui") == original-binary && -x $HOME/.local/bin/sangui ]]
    [[ $(cat "$XDG_DATA_HOME/applications/sangui.settings.desktop") == old-settings ]]
    [[ $(stat -c %a "$XDG_DATA_HOME/applications/sangui.settings.desktop") == 600 ]]
    [[ ! -e $XDG_DATA_HOME/applications/sangui.agent-hub.desktop ]]
    [[ ! -e $XDG_DATA_HOME/sangui/wallpapers/pulse.jpg ]]
    [[ -z $(find "$work/conflicts" "$XDG_DATA_HOME" -name '.sangui-install.*' -print) ]]
}
status=0
DISTRO=arch FAIL_STAGE=1 sangui_install --skip-deps || status=$?
[[ $status == 42 ]]
assert_restored
status=0
DISTRO=arch FAIL_PUBLISH=1 sangui_install --skip-deps || status=$?
[[ $status == 43 ]]
assert_restored
status=0
DISTRO=arch FAIL_BINARY=1 sangui_install --skip-deps || status=$?
[[ $status == 44 ]]
assert_restored
DISTRO=arch sangui_install --skip-deps
[[ -x $HOME/.local/bin/sangui ]]
[[ ! -e $HOME/.local/share/applications/sangui.settings.desktop ]]
cmp "$root/assets/sangui.settings.desktop" "$XDG_DATA_HOME/applications/sangui.settings.desktop"
cmp "$root/assets/pulse.jpg" "$XDG_DATA_HOME/sangui/wallpapers/pulse.jpg"
[[ -f $XDG_DATA_HOME/applications/sangui.agent-hub.desktop ]]
[[ -f $XDG_DATA_HOME/icons/hicolor/scalable/apps/sangui-settings.svg ]]
[[ -f $XDG_DATA_HOME/icons/hicolor/scalable/apps/sangui-agent-hub.svg ]]
[[ -f $XDG_DATA_HOME/sangui/wallpapers/pulse-angular.jpg ]]
echo 'PASS: installer planning, conflicts, custom XDG, staged rollback and local assets'
