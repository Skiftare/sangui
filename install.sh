#!/usr/bin/env bash
# Build the main shell as the current user. Only the package manager uses sudo.
set -euo pipefail

sangui_os_id() {
    awk -F= '$1=="ID" { gsub(/^"|"$/, "", $2); print $2; exit }' /etc/os-release
}

sangui_install() (
    local dry=0 skip=0 distro root work answer
    local -a deps
    while (($#)); do
        case $1 in
            --help|-h)
                echo 'Usage: ./install.sh [--dry-run] [--skip-deps]'
                echo 'Arch/CachyOS; Debian/Ubuntu and Fedora are experimental.'
                echo 'Install Blood first: https://github.com/anomalyco/blood#readme'
                echo '--dry-run prints the plan; --skip-deps avoids sudo.'
                return ;;
            --dry-run) dry=1 ;;
            --skip-deps) skip=1 ;;
            *) echo "Unknown option: $1" >&2; return 2 ;;
        esac
        shift
    done
    if [[ $(id -u) == 0 ]]; then
        echo 'Do not run this installer as root.' >&2; return 2
    fi
    root=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
    distro=$(sangui_os_id)
    case "$distro" in
        arch|cachyos)
            deps=(pacman -S --needed base-devel clang lld git pkgconf wayland cairo libxkbcommon glib2 json-c gdk-pixbuf2 librsvg ttf-dejavu hicolor-icon-theme) ;;
        debian|ubuntu)
            deps=(apt-get install build-essential clang lld git pkg-config libwayland-dev libcairo2-dev libxkbcommon-dev libglib2.0-dev libjson-c-dev libgdk-pixbuf-2.0-dev librsvg2-common fonts-dejavu-core fonts-dejavu-mono hicolor-icon-theme) ;;
        fedora)
            deps=(dnf install gcc clang lld git pkgconf-pkg-config wayland-devel cairo-devel libxkbcommon-devel glib2-devel json-c-devel gdk-pixbuf2-devel librsvg2 dejavu-sans-fonts dejavu-sans-mono-fonts hicolor-icon-theme) ;;
        *)
            echo "Unsupported distribution: $distro. See docs/guide.md for manual dependencies." >&2; return 2 ;;
    esac
    if [[ $distro != arch && $distro != cachyos ]]; then
        echo 'Experimental distro: native dependencies are mapped, but Sangui has not been validated here.'
    fi
    if ((!skip)); then printf 'Dependencies:'; printf ' %q' sudo "${deps[@]}"; printf '\n'; fi
    echo 'Build: Blood 0.0.25 (Clang 16+), configure includes from pkg-config on non-Arch systems.'
    printf 'Install: %s/.local/bin/sangui, resources in %s/.local/share\n' "$HOME" "$HOME"
    if ((dry)); then return; fi

    export PATH="$HOME/.blood/bin:$PATH"
    if ! command -v blood >/dev/null; then
        echo 'Blood is required. Install it from https://github.com/anomalyco/blood#readme and rerun.' >&2; return 1
    fi
    if ((!skip)); then
        command -v "${deps[0]}" >/dev/null || { echo "Missing package manager: ${deps[0]}" >&2; return 1; }
        command -v sudo >/dev/null || { echo 'sudo unavailable; install dependencies manually and use --skip-deps.' >&2; return 1; }
        read -r -p 'Run the dependency installation shown above? [y/N] ' answer || return 1
        [[ $answer == y || $answer == Y ]] || { echo 'Cancelled.'; return 1; }
        sudo "${deps[@]}" || return $?
    fi
    for cmd in clang pkg-config install; do
        command -v "$cmd" >/dev/null || { echo "Missing tool: $cmd" >&2; return 1; }
    done
    pkg-config --exists wayland-client wayland-cursor cairo xkbcommon gio-unix-2.0 json-c gdk-pixbuf-2.0 ||
        { echo 'Missing development headers/libraries. Install the dependencies above.' >&2; return 1; }

    cd -- "$root" || return $?
    work=$(mktemp -d) || return $?
    trap 'rm -rf -- "$work"' EXIT
    unset BLOOD_CC
    if [[ $distro != arch && $distro != cachyos ]]; then
        # Blood 0.0.25 accepts a clang wrapper via BLOOD_CC. Resolve
        # multiarch headers rather than altering the checked-in manifest.
        cat >"$work/clang" <<'WRAPPER'
#!/usr/bin/env bash
set -euo pipefail
flags=$(pkg-config --cflags gio-unix-2.0 gdk-pixbuf-2.0)
read -r -a includes <<< "$flags"
exec "$SANGUI_CLANG" "${includes[@]}" "$@"
WRAPPER
        chmod 755 "$work/clang"
        export SANGUI_CLANG="$(command -v clang)"
        export BLOOD_CC="$work/clang"
    fi
    blood toolchain install 0.0.25 || return $?
    BLOOD_TOOLCHAIN=0.0.25 blood build --release -o "$work/sangui" || return $?

    install -Dm755 "$work/sangui" "$HOME/.local/bin/sangui"
    install -Dm644 assets/sangui.settings.desktop "$HOME/.local/share/applications/sangui.settings.desktop"
    install -Dm644 assets/sangui.agent-hub.desktop "$HOME/.local/share/applications/sangui.agent-hub.desktop"
    install -Dm644 assets/sangui-settings.svg "$HOME/.local/share/icons/hicolor/scalable/apps/sangui-settings.svg"
    install -Dm644 assets/sangui-agent-hub.svg "$HOME/.local/share/icons/hicolor/scalable/apps/sangui-agent-hub.svg"
    install -Dm644 assets/pulse.jpg "$HOME/.local/share/sangui/wallpapers/pulse.jpg"
    install -Dm644 assets/pulse-angular.jpg "$HOME/.local/share/sangui/wallpapers/pulse-angular.jpg"
    echo 'Installed. Add ~/.local/bin to PATH if needed and follow README Quick start.'
)

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    sangui_install "$@"
fi
