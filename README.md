# Sangui — experimental CPU renderer

Native Wayland panel written in Blood, targeting Niri and Hyprland. This experimental branch replaces Blood's GPU-backed `ui` package with a minimal Wayland shared-memory (wl_shm) host and Cairo image renderer. It does **not** replace the main branch.

## What is implemented

- Full-width top layer surface, 36 logical pixels, exclusive zone, no keyboard focus.
- Same useful panel as the initial GPU prototype: Sangui, detected compositor, local clock, and a clickable Quit button.
- The model, layout, styling, timer and hit testing are Blood. The small native C host owns Wayland protocol objects, bounded double buffering, pointer events and Cairo pixel primitives.
- Only repaint after a configure, released buffer needed for repaint, or a displayed clock change. Shared-memory buffers are never overwritten before compositor release. Integer output scale is handled; fractional scale and multi-output panels are not yet implemented.
- No WebGPU, Vulkan runtime, Qt, GTK or browser is needed by Sangui. Cairo can link X11-related libraries depending on distribution packaging but this program neither creates X11 windows nor requires an X server.

## Arch / CachyOS build

```sh
sudo pacman -S --needed base-devel clang lld git wayland cairo ttf-dejavu
```

Install Blood 0.0.25 using the [official instructions](https://github.com/anomalyco/blood#readme). The manifest pins this version. No `blood pkg fetch`, wgpu-native download or Vulkan setup is needed by this branch.

```sh
blood toolchain install 0.0.25
blood test
blood check
blood lint
blood build --release -o ./sangui
./sangui
```

Run inside Niri or Hyprland. The compositor must implement wlr-layer-shell; no ordinary xdg toplevel fallback is provided. Stop any previous bar before running the experiment. Do not autostart until you have tested on your compositor. The working directory must not contain build-time variables (`BLOOD_CC`) pointing to the old wgpu toolchain wrapper.

## Preview and testing (no session required)

```sh
./sangui --preview preview.png
python3 tests/preview.py ./sangui
```

The preview uses the actual Blood layout and CPU renderer, with deterministic Niri and 09:41 labels. It does not go through Wayland. Optional test scripts use Python 3 (standard library only). `tests/mock_wayland.py` is an additional experimental client/protocol smoke test that creates a local Unix socket and inspects real client buffers; it was **not run successfully in the cloud sandbox**, which denies AF_UNIX sockets. Try it separately on your computer:

```sh
python3 tests/mock_wayland.py ./sangui
```

## Tradeoffs and results

For a typical bar, GPU rendering is unnecessary: two 1920×36×4-byte XRGB8888 buffers cost at most 552,960 bytes (540 KiB) of pixel storage; two 3840×36 buffers cost 1,105,920 bytes (~1.05 MiB). Each buffer grows with scale squared; there is a 64 MiB cap per buffer. The client also uses normal process memory, Cairo glyph/font caches, and the compositor will have its own costs.

Verified in a Linux x86_64 environment, using the official Blood 0.0.25 toolchain and Clang 19.1.7:

- 3/3 Blood unit tests, `blood check` success, `blood lint` 0 findings, actual native release build with Wayland and Cairo headers/linking success.
- Preview test validates drawn non-background glyphs in all four labels and the actual PNG dimensions. Its measured process peak RSS is 8.5–9.7 MiB across two measured runs (single render and PNG export, not live idle RSS or PSS).
- The release executable is 183,152 bytes (~179 KiB), excluding its shared libraries. A like-for-like GPU release build/runtime measurement is unavailable; an older headless stub binary is not a valid GPU RSS or size baseline. The release binary's direct dynamic dependencies are `libwayland-client.so.0`, `libcairo.so.2`, and `libc.so.6` on the test system; transitive Cairo dependencies are platform-specific. No wgpu or Vulkan libraries appear in `ldd`.
- Real Niri/Hyprland behavior, pointer events, live idle RSS and compositor memory have not been independently measured. The local protocol fixture could not open a Unix socket due to sandbox restrictions.

Blood's existing `ui` package currently has a GPU-only Linux renderer. Its documented wgpu-native default memory block reservations start at 128 MiB device-local and 64 MiB CPU-visible; recompiling wgpu-native with `MemoryHints::MemoryUsage` reduces the initial block sizes to 8 and 4 MiB. See [the Blood 0.0.25 UI README](https://github.com/anomalyco/blood/blob/v0.0.25/pkg/ui/README.md#linux-use-less-gpu-memory). Reservation sizes are **not** process RSS measurements. That route keeps Blood `ui` layout, text shaping, motion, and other features, but still depends on wgpu/Vulkan and additional packages. The CPU branch deliberately does not emulate Blood `ui` wholesale: all current panel content is drawn, but complex shaping/bidi, GPU visual effects, animations and richer accessibility need additional work. Cairo's toy-text API is sufficient only for the current simple labels; a future complex layout would need HarfBuzz/Pango or a similar shaping library. Animated or larger surfaces could favor GPU rendering again.

## Architecture

- `src/model.blood`, `src/main.blood`: platform-independent panel model and screen-space layout, native-host service calls.
- `native/host.c`: tiny native Wayland/Cairo host, two shared-memory buffers plus transient Cairo context.
- `native/*protocol*`: generated Wayland protocol bindings; see third-party notices.
- `tests/`: deterministic rendering and experimental native protocol smoke tests.

Branch intended for evaluation; main remains the original GPU prototype.
