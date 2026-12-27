# Sangui

Experimental native Wayland desktop shell, written in [Blood](https://github.com/anomalyco/blood) for Niri and Hyprland. No Qt, GTK, Electron or webview runtime.

## Prototype

A real `wlr-layer-shell` top panel: stretches horizontally, reserves 36 logical pixels, never requests keyboard focus, displays the detected compositor and local time, and has a Quit button. The renderer is Blood's GPU-backed `ui` package. Sangui refuses to use an ordinary toplevel as a substitute for a panel.

Compositor detection uses `NIRI_SOCKET` and `HYPRLAND_INSTANCE_SIGNATURE`; missing or ambiguous session metadata falls back to a generic Wayland label. This is detection only, **not** workspace/window IPC yet. Start from a terminal inside the compositor session. No session configuration is modified automatically.

## Build on Arch / CachyOS (x86_64)

Install build prerequisites on an up-to-date system:

```sh
sudo pacman -S --needed base-devel clang lld git curl unzip \
  wayland wayland-protocols libxcb libxkbcommon freetype2 harfbuzz \
  fontconfig dbus vulkan-icd-loader ttf-dejavu
```

A working Vulkan driver is also required (e.g. `vulkan-radeon` for AMD, `vulkan-intel` for Intel, or the matching NVIDIA driver/userspace packages already installed on your system). Blood `ui` requires Clang 19+ and wgpu-native v29. Follow the [official Blood installation instructions](https://github.com/anomalyco/blood#readme), then install the pinned toolchain:

```sh
blood toolchain install 0.0.25
```

The repository's `package.blood` pins Blood 0.0.25, and `package.lock` records the exact upstream revisions. Install wgpu-native from the [official v29.0.1.1 release](https://github.com/gfx-rs/wgpu-native/releases/tag/v29.0.1.1); the Linux x86_64 asset is `wgpu-linux-x86_64-release.zip`. Extract it into `~/.local/wgpu-native` (that directory should directly contain `include/webgpu/` and `lib/libwgpu_native.so`). For a user-local install, create this compiler wrapper, following [Blood's Linux UI documentation](https://github.com/anomalyco/blood/blob/v0.0.25/pkg/ui/README.md#linux-install-wgpu-native-outside-the-system-search-paths):

```sh
mkdir -p "$HOME/.local/bin"
cat > "$HOME/.local/bin/sangui-clang" <<'WRAPPER'
#!/bin/sh
prefix="$HOME/.local/wgpu-native"
exec clang -DUI_LINUX_HAS_WGPU=1 -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" "$@"
WRAPPER
chmod +x "$HOME/.local/bin/sangui-clang"
export BLOOD_CC="$HOME/.local/bin/sangui-clang"
```

Alternatively, Blood's default Linux UI build searches `/usr/local/include` and `/usr/local/lib` for the wgpu headers and shared library. Set the wrapper only for a user-local installation.

From the cloned repository:

```sh
blood pkg fetch
blood check
blood test
blood build -o ./sangui
./sangui
```

Avoid autostart until you have tested the prototype interactively. When satisfied, launch the absolute path from your Niri `spawn-at-startup` or Hyprland `exec-once` configuration. Remove or stop your existing bar first if you don't want two panels reserving screen space.

## Architecture

- `src/model.blood`: compositor detection, clock formatting and layer-shell options.
- `src/main.blood`: native window lifecycle, event loop and GPU UI; updates the clock only when its displayed value changes.
- `src/model_tests.blood`: deterministic tests for both compositor branches, clock formatting and layer-shell placement.

Next steps: Niri and Hyprland IPC adapters for workspaces, multi-monitor/hotplug handling, settings and widgets, notifications and media. These are deliberately not implemented in the prototype.

## Verification

The package was tested using Blood 0.0.25 on Linux x86_64 (Clang 19.1.7): `blood test`, `blood check`, `blood lint` and `blood build` are the expected checks. The build environment had no Wayland development headers or wgpu renderer, so the build used Blood's headless native stubs. The no-Wayland startup error is tested manually; the live GPU window, reservations and Niri/Hyprland behavior still need smoke testing on a real compositor.

Blood is pre-alpha and its APIs may change. Sangui is not yet a full desktop shell.
