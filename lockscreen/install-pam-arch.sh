#!/usr/bin/env bash
# This script is never run with sudo. makepkg builds as the ordinary user and
# pacman performs the normal, explicitly confirmed package installation.

sangui_pam_guard() {
    local root=$1 uid=$2 trusted_uid=${3:-0} id login ownership mode
    if [[ $uid == 0 ]]; then
        printf '%s\n' 'Refusing root: run the installer as your normal user.' >&2
        return 2
    fi
    id=$(awk -F= '$1=="ID" { gsub(/^"|"$/, "", $2); print $2; exit }' "$root/etc/os-release" 2>/dev/null) || return 2
    case "$id" in
        arch|cachyos) ;;
        *) printf '%s\n' 'This PAM package supports Arch Linux and CachyOS only.' >&2; return 2 ;;
    esac
    if [[ -e $root/etc/pam.d/sangui-lock || -L $root/etc/pam.d/sangui-lock ]]; then
        printf '%s\n' 'Existing /etc/pam.d/sangui-lock (file or symlink): left unchanged. Review it before testing authentication.' >&2
        return 2
    fi
    login=$root/etc/pam.d/login
    if [[ ! -f $login || -L $login || ! -s $login ]]; then
        printf '%s\n' 'The system login PAM policy is missing, empty or a symlink. Refusing installation.' >&2
        return 2
    fi
    read -r ownership mode < <(stat -c '%u %a' -- "$login") || return 2
    if [[ $ownership != "$trusted_uid" || ! $mode =~ ^[0-7]{3,4}$ ]] || (( (8#$mode & 8#022) != 0 )); then
        printf '%s\n' 'The system login PAM policy is not trusted (owner or write permissions). Refusing installation.' >&2
        return 2
    fi
}

sangui_install_pam() {
    local here
    sangui_pam_guard / "$(id -u)" || return $?
    command -v makepkg >/dev/null || { printf '%s\n' 'Install the normal Arch base-devel toolchain before running this script.' >&2; return 2; }
    here=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P) || return 2
    cd -- "$here/packaging/arch" || return 2
    printf '%s\n' 'Installing the dedicated Sangui PAM service via pacman (normal login + account policy). Existing services are never replaced.'
    # No --overwrite or --noconfirm. Pacman owns the file and rejects conflicts.
    makepkg -Cfsi || return $?
    printf '%s\n' 'Package installation completed. Before using the lock binding, run sangui-lock --test-auth and --check as your normal user.'
}

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    sangui_install_pam "$@"
fi
