# Sangui — native Wayland shell

Lightweight Windows-like panel and application launcher, written in Blood for Niri and Hyprland. The interface is inspired by [RSHELL](https://github.com/krimax409/RSHELL) (bottom bar, centered Start, workspace tabs, local indexed search, fine lines and mono text), but it uses Sangui's own palette, code and layout. No RSHELL code or assets are included.

## Features in this experimental desktop branch

- Bottom layer-shell panel (36 logical pixels, exclusive zone) with centered Start, workspace buttons, focused window title, layout name, local clock.
- Separate 440×500 launcher surface. Search installed XDG desktop entries; GIO handles visibility, desktop entry parsing and application launching. Search matches folded name/desktop ID and common Russian-to-Latin physical-key fallback (e.g. `еуд` → `tel`). Up/down, Enter, Escape, Backspace and click selection work through xkbcommon keyboard input. Nine visible results; refine search for additional applications.
- Niri uses its JSON event stream; Hyprland uses socket2 and bounded event-triggered snapshots via socket1. The workspace buttons use native IPC, no shell command interpolation. Missing IPC is shown as no workspace state and a dash for the layout.
- Native Wayland shared-memory buffers plus Cairo; no wgpu/Vulkan/Qt/GTK/WebView. GIO/GLib, xkbcommon and json-c are lightweight system dependencies (GIO is not GTK). Two lazily allocated bounded buffers per surface; launcher resources are released on close. Wait on Wayland/compositor sockets and 1-second clock timeout. No periodic IPC queries when idle.
- Integer output scaling, single panel on compositor-chosen output. Menu uses exclusive keyboard focus only when open. No full IME/Compose, key repeat, pins, icons, app task list, SNI tray, audio/net controls, fractional scale or multi-output support yet; focused-window status is not a full task switcher. Niri/Hyprland behavior needs a real session test.

## Arch / CachyOS

```sh
sudo pacman -S --needed base-devel clang lld git wayland cairo libxkbcommon glib2 json-c ttf-dejavu
# Install Blood 0.0.25 using https://github.com/anomalyco/blood#readme
blood toolchain install 0.0.25
unset BLOOD_CC
blood test
blood check
blood lint
blood build --release -o ./sangui
./sangui
```

The manifest uses Arch GLib include directories. Other distributions with different header locations may require a compiler wrapper with `pkg-config --cflags gio-unix-2.0`.
Stop your previous bar before trying Sangui. You can close it via `sangui stop` or Ctrl+C in the terminal. Start opens and closes the launcher; select an app and launch, or Escape to close.

## Preview and tests

```sh
./sangui --preview preview.png
./sangui --preview-menu menu.png
./sangui --preview-menu-search 'еуд' menu-search.png
python3 tests/preview.py ./sangui
cc tests/ipc_test.c -ljson-c -o ipc-test && ./ipc-test
python3 tests/mock_wayland.py ./sangui
```

The panel preview uses explicitly deterministic fixture data (workspace 2, English layout, demo focused title, 09:41). The launcher preview uses your actual application catalog. The Python preview test isolates the catalog under a temporary XDG directory. Native IPC parser tests are real C code with fixture JSON; they do not prove compatibility with a running compositor. The optional protocol smoke fixture requires UNIX sockets; unavailable in the cloud sandbox, so the real Wayland and compositor sessions have not been independently verified. Headless measurements are not live idle PSS/RSS.

## Architecture

- Blood `src/main.blood`, `src/model.blood`: panel and menu layout, clock, selection/lifecycle and dispatch.
- `native/host.c`: Wayland protocol, bounded CPU buffers, Cairo primitives, xkbcommon keyboard, GIO catalog and filtering.
- `native/ipc.c`: compositor adapters and state.
- `native/*protocol*`: generated protocol bindings, see third-party notices.

The original GPU prototype is preserved at commit `851c4973`. Main uses the CPU renderer.

### Verified development measurements

Blood 0.0.25, Clang 19.1.7, Linux x86_64: release ELF 205,280 bytes (shared system libraries excluded). In headless preview runs, observed peak child RSS was about 9.75 MiB for the panel and 8.67 MiB for the launcher, including one render and PNG write. These are separate process runs, not simultaneous live panel+launcher measurements or comparable to RSHELL's live PSS. All three Blood tests, typecheck, lint, release build, real preview/search and fixture IPC parser tests passed. No wgpu or Vulkan in the binary's dynamic dependencies.

## Runtime controls and Hyprland binds

Run one daemon per Wayland display. The Quit button is removed; use `sangui stop`, Ctrl+C, or the service manager to stop it. `sangui toggle` opens/closes Start; `sangui runner` toggles a separate runner. Prefix a runner query with `>` for explicit command mode, then press Enter. Argument quoting is supported, shell expansion/pipelines are deliberately not; no execution takes place while typing.

For current Lua-based Hyprland config:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("sangui")
end)
hl.bind("Super_L", hl.dsp.exec_cmd("sangui toggle"), { release = true })
hl.bind("SUPER + Space", hl.dsp.exec_cmd("sangui runner"))
```

For legacy hyprland.conf use release bind as documented:

```conf
exec-once = sangui
bindr = SUPER, SUPER_L, exec, sangui toggle
bind = SUPER, SPACE, exec, sangui runner
```

Use a complete executable path if Sangui is not in PATH. See [Hyprland bind docs](https://wiki.hypr.land/configuring/core/binds/#binding-modkeys-only). The documented Super release pattern is intended not to trigger when part of an ordinary key combo; confirm on your Hyprland version. We have not modified your config or tested the live compositor keyboard binding.
