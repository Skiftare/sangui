# User and developer guide

[Back to Sangui](../README.md)

A native, customizable Wayland desktop shell with a Blood event loop and layout model. Native platform bindings and remaining UI paths use C and are being migrated toward Blood. Hyprland first; a partial Niri adapter is retained. The renderer uses Wayland shared memory and Cairo, not wgpu, Vulkan, Qt, GTK or a webview. Sangui has its own source and visual assets.

## Current development build

- **Panel:** optionally on all displays, with a bottom layer-shell bar with compact icon-only app dock, left/center/right zones, configurable modules, native workspace tabs, grouped Hyprland windows and persistent pinned launchers (click to focus/cycle or launch, drag to reorder, right-click for window actions), actual themed app icons, active-workspace layout indicator, language (full name / two letters / keyboard-layout flag), clock. Empty task lists and unavailable IPC are not replaced with dummy data. No Quit button.
- **Start:** configurable Home, folders and Places shortcuts, with a scrollable all-apps grid, live UTF-8 search with Cyrillic/Latin transliteration, Russian physical-key fallback, bounded typo correction (for example `telgram` or `telegarm` finds Telegram), and local search aliases; Ctrl+Backspace deletes a word, Ctrl+A selects the query, XDG application icon lookup, panel pin badges and right-click application actions, folders from config, click or Enter to launch. Right-click does not launch. Arrows navigate; Escape backs out of folders/closes.
- **Runner:** compact input-only launcher, centered on the output by default. Results reveal in a short interruptible expansion after typing; change placement under Settings → Launcher. Type `>` for explicit local command mode (shell-style quoting, no shell expansion/pipelines). Only explicit Enter/click runs the command; typing and previews never execute.
- **Constructor:** resizable xdg-toplevel Settings window (app ID `sangui.settings`, independent of the panel and launcher), opened from Start, CLI or optional keybind, live schematic with zone swapping, toggleable modules, persistent drag-to-zone and reorder, editable padding and gap, six task-oriented sections and searchable settings. Select an installed theme to apply, cycle local menu-background images, choose language representation. `sangui reload` rereads manually edited configuration. See [Settings groups](settings-groups.md), [widget instances](widget-instances.md), [semantic icons](semantic-icons.md), [motion](motion.md) and the [file picker](file-picker.md).
- **Tray:** StatusNotifierItem/AppIndicator host, starts a watcher only if none owns the standard name; uses existing watcher otherwise. Visible and hidden groups, drag reorder and drag between groups (SNI Id based, persisted), item icon theme/pixmap, dynamic registration/removal/status, click Activate, middle SecondaryActivate, right ContextMenu or basic D-BusMenu popup (submenu, enabled/visible, toggle indicators). No XEmbed fallback. The full D-Bus protocol has not been live-tested.
- **Extensions:** optional reviewed Blood plugin builds with explicit per-capability approval, a separate native sandbox companion and guarded panel/action integration. Old command manifests are inert. See the [Plugin SDK](../plugin-sdk/README.md) and [Settings integration](../plugin-sdk/runtime/SETTINGS.md).

## Arch / CachyOS

```sh
sudo pacman -S --needed base-devel clang lld git wayland cairo libxkbcommon glib2 json-c gdk-pixbuf2 librsvg ttf-dejavu hicolor-icon-theme
# Install Blood 0.0.25 using https://github.com/anomalyco/blood#readme
blood toolchain install 0.0.25
unset BLOOD_CC
blood test
blood check
blood lint
blood build --release -o ./sangui
./sangui
```

For readable English and Cyrillic text, install at least one system sans and mono font supporting both scripts (for example Noto Sans and Noto Sans Mono or DejaVu Sans). The renderer checks glyph coverage before selecting a face. SVG decoding uses the installed GdkPixbuf loader. GLib/GdkPixbuf are not GTK. Icon search handles the configured theme and inheritance, XDG directories, hicolor/Adwaita/Breeze and pixmaps; missing icons fall back to a monogram. Other distributions with different GLib/GdkPixbuf header directories may need a Clang wrapper with `pkg-config --cflags gio-unix-2.0 gdk-pixbuf-2.0`.

For user-local installation (including the Settings application's official icon), from the built checkout:

```sh
install -Dm755 sangui "$HOME/.local/bin/sangui"
install -Dm644 assets/sangui.settings.desktop "$HOME/.local/share/applications/sangui.settings.desktop"
install -Dm644 assets/sangui.agent-hub.desktop "$HOME/.local/share/applications/sangui.agent-hub.desktop"
install -Dm644 assets/sangui-settings.svg "$HOME/.local/share/icons/hicolor/scalable/apps/sangui-settings.svg"
install -Dm644 assets/sangui-agent-hub.svg "$HOME/.local/share/icons/hicolor/scalable/apps/sangui-agent-hub.svg"
install -Dm644 assets/pulse.jpg "$HOME/.local/share/sangui/wallpapers/pulse.jpg"
install -Dm644 assets/pulse-angular.jpg "$HOME/.local/share/sangui/wallpapers/pulse-angular.jpg"
```

These files are not installed automatically; remove those user-local files to uninstall. Settings uses the XDG app ID `sangui.settings`, matching the shipped desktop entry.

Stop any old panel first. Sangui uses a private, per-display control socket under XDG_RUNTIME_DIR (single daemon per Wayland display).

```sh
sangui toggle     # Start
sangui runner     # app/command runner
sangui settings   # panel designer, also available in Start
sangui tray       # compact hidden SNI icons
sangui clipboard  # open history popup (opt-in history)
sangui agent-hub  # optional local ACP drawer
sangui capture region # configured screenshot behavior
sangui reload     # read local config again
sangui layout-refresh # query the current Hyprland workspace layout now
sangui stop       # stop shell; no Quit widget
```

For current Hyprland Lua config, the official [solo modifier release binding](https://wiki.hypr.land/configuring/core/binds/#binding-modkeys-only) is:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("sangui")
end)
hl.bind("Super_L", hl.dsp.exec_cmd("sangui toggle"), { release = true })
hl.bind("SUPER + Space", hl.dsp.exec_cmd("sangui runner"))
hl.bind("SUPER + SHIFT + Space", hl.dsp.exec_cmd("sangui settings"))
```

For older hyprland.conf:

```conf
exec-once = sangui
bindr = SUPER, SUPER_L, exec, sangui toggle
bind = SUPER, SPACE, exec, sangui runner
bind = SUPER SHIFT, SPACE, exec, sangui settings
```

Use the absolute binary path if it isn't installed in PATH. The release bind is documented to avoid triggering on another Super combination; verify this with your compositor/version and existing binds. Sangui attempts current Lua focus dispatch then legacy focus dispatch, using only validated numeric workspace IDs and hexadecimal window addresses. No config edits are performed automatically. Hyprland currently offers no documented per-focus-dispatch no-warp flag. To disable pointer warps globally yourself, consult the official `cursor.no_warps` option (legacy `cursor:no_warps`); Sangui never changes it.

The tiling/scrolling indicator reads the active workspace's actual layout. Workspace and config events refresh it immediately; Hyprland's socket2 does not currently announce an in-place layout rule change. Without a bridge, Sangui checks infrequently (every three seconds) for compatibility. To remove that delay and stop the periodic check, optionally add this [documented Lua event](https://wiki.hypr.land/configuring/core/advanced-configuration/events/) to your Hyprland configuration:

```lua
hl.on("config.props_refreshed", function()
    hl.dispatch(hl.dsp.event("sangui-layout"))
end)
```

For older/custom layout switch scripts, invoke `sangui layout-refresh` after the change has taken effect. Sangui does not write these bindings or change compositor settings.

To capture menus and the panel as they appear at the moment of a screenshot, bind Win+Shift+S to `sangui screenshot edit region` and Print to `sangui screenshot edit screen`. When the shell is running, these commands first ask it to freeze the currently mapped desktop, before the editor receives focus. The editor receives a private anonymous PNG file descriptor. Nothing is saved or copied until you choose an export; external capture commands may run only after popup focus has already changed.

## Configuration

Settings enum controls open dropdowns; click numeric values to edit (Enter applies, Esc cancels), or use the step buttons. Surface opacity sliders apply while dragged and persist once on release. The Themes and Wallpaper pages expose the actual Color source (Theme or Wallpaper); choosing a theme explicitly switches source to Theme. Automatic Hyprland export is independent and uses whichever palette is active.

Screenshot Settings defaults to `[screenshot] include_cursor=false`, PNG, `behavior=editor`, `copy=false` and the standard Pictures/Screenshots folder (optional absolute `directory`). To use the configured capture behavior in manual compositor bindings, use `sangui capture region` and `sangui capture screen`; explicit `sangui screenshot edit ...` or `sangui screenshot region/screen --copy` continue to override the default behavior. The configured cursor and save directory apply to all Sangui captures. No screen data is copied automatically unless you enable direct-copy and explicitly invoke capture.


Appearance → Style → Menu background can select None, Follow wallpaper, Pulse, Pulse Angular or local images in the Sangui backgrounds directory. The background is cropped to Start, preserves the configured surface alpha, and does not change your desktop wallpaper.

The constructor persists changes to `$XDG_CONFIG_HOME/sangui/config.ini` (defaults to `~/.config/sangui/config.ini`). New layouts use [stable widget instances](widget-instances.md); the following module and zone example illustrates the legacy migration format, not a way to overwrite an existing `instances-v1` payload. The order is literal within each zone; the center zone is centered by its actual measured total width and clamped between the left/right zones. Narrow displays clip available task slots and show a count when space allows. Hiding every widget is recoverable via `sangui settings` or editing the file and reloading.

```ini
[panel]
modules=workspaces;start;runner;tasks;wm-layout;language;tray;clock;
language=1
labels=false
padding=4
gap=2

[zones]
workspaces=0
start=1
runner=1
tasks=1
wm-layout=2
language=2
tray=2
clock=2

[appearance]
motion=true
theme=Sangui
icons=breeze
background=

[runner]
# center, bottom, top (legacy bottom boolean is still read)
position=center

[wallpaper]
selected=Pulse
managed=false
auto_palette=false

[theme_export]
hyprland=false

[effects]
preset=Soft
panel=96
start=96
runner=96
settings=96
tray=96

[taskbar]
preview_delay=350
pins=org.telegram.desktop.desktop;firefox.desktop;

[folders]
Development=code.desktop;org.gnome.Builder.desktop;
Media=org.videolan.VLC.desktop;org.gimp.GIMP.desktop;
```

Desktop IDs must match installed .desktop filenames (examples may not exist on your machine). Pins belong to the panel, not the Start sort order. Existing `[start] pins` are read as taskbar pins until saved in the new `[taskbar]` section. Right-click a grid item to open, pin/unpin in the panel, remove from its current folder, hide it from Start, or edit the local shortcut. Hidden apps remain searchable in Quick Run, where their context menu can restore them to Start. Name, icon and command overrides stay in Sangui’s config and never modify or uninstall system applications. Empty override restores the desktop default. Search and launch use the edited name and command; folders are configured locally and their names appear as grid cards. The grid pages automatically as arrow selection advances. Language 0=full, 1=two letters (default), 2=flag when known; otherwise two-letter or neutral fallback. Flags indicate keyboard-layout conventions, not nationality. Change format in the Language settings; clicking the indicator does not change it. Labels are off by default. Zones 0/1/2 mean left/center/right. Move a module by clicking its L/C/R selector or dragging its grip into a zone in the panel preview. Drag one whole zone onto another to swap their contents; the Appearance tab moves Start, Run, and tasks together. Panel padding and gap are logical pixels. Settings changes apply and persist immediately. Animations can be disabled in Appearance; transitions are frame-callback driven and do not continuously redraw while idle.

### Themes and menu backgrounds

Built-in **Sangui**, **Tundra**, **Paper**. Create a file under `~/.config/sangui/themes/Graphite.ini`:

```ini
[colors]
background=#15181d
panel=#101317
card=#242932
accent=#89b4fa
text=#e4e6eb
muted=#a4a9b5
line=#343943
```

Select it in Settings → Appearance → Themes, or set `theme=Graphite` and reload. Theme files are data, not executable scripts. Place PNG/JPG/WebP files in `~/.config/sangui/backgrounds/`; Settings → Appearance → Style selects them and previews them directly in the menu surface. This controls **Sangui menu** backgrounds, not the compositor desktop wallpaper or system-wide GTK/terminal theme. Images are size-bounded, translucent behind the UI.

### Plugins

Legacy `plugins/*.ini` command entries are inert and their commands never execute. Use only a reviewed local Blood build through the optional [Plugin SDK](../plugin-sdk/README.md) and [native Settings integration](../plugin-sdk/runtime/SETTINGS.md). Build/install a trusted companion alongside `sangui`; explicit permission grants and an actual successful sandbox probe are mandatory. Direct Quick Run plugin dispatch and per-plugin editable settings remain unimplemented.

## Tests and preview

```sh
./sangui --preview preview.png
./sangui --preview-menu menu.png
./sangui --preview-menu-search 'еуд' menu-search.png
./sangui --preview-runner '>echo hello' runner.png
./sangui --preview-settings settings.png
./sangui --preview-settings-window settings-window.png
./sangui --preview-panel 1920 2 panel-2x.png
./sangui --preview-surface start 2 start-2x.png
./sangui --preview-surface tray-overflow 1 tray.png
./sangui --preview-tray-panel 2 tray-panel-2x.png
python3 tests/tray_visual.py ./sangui
python3 tests/preview.py ./sangui
# Lower-level native ABI and interaction fixtures: see respective component guides.
python3 tests/mock_wayland.py ./sangui
```

The bar preview uses explicitly deterministic preview workspace/window/layout data, not real live state. Menu preview uses actual XDG apps; tests isolate them under temporary XDG directories. Native tests exercise event/snapshot parsing, config persistence, control command whitelist, SNI registration/visibility/removal, ARGB decoding and D-BusMenu layout parsing. They are **not** a substitute for running Hyprland/Niri or a real Discord/Telegram tray. Protocol fixtures use synthetic local sockets; live compositor/hardware integration still needs target-session validation. On a real Hyprland session, verify: solo Super vs Super-key combinations, menu keyboard focus, active and inactive tasks/workspaces, external tray watcher coexistence, menu activation, themes/settings persistence, and memory over time.

### README image

From a built checkout, run `python3 docs/render-preview.py ./sangui` (requires Pillow). The script composites native offscreen panel, Start Home and Settings PNGs over the bundled Pulse wallpaper. It uses a fresh temporary config, only the system app catalog under `/usr/share`, and sample panel state. It never connects to a compositor or captures the desktop. Fonts, icons and installed applications vary by machine.

## Performance and limitations

Two owned CPU pixel buffers per layer surface, released/reused only after compositor release; no GPU renderer. Surface transitions use compositor frame callbacks only for the ~140 ms transition window; pointer motion within a single hit region does not request another frame. Dynamic system libraries handle fonts, SVG/PNG icon loading, D-Bus and application launch. No Qt/GTK/browser runtime. Icons have a bounded 96-image cache; only active menu resources are retained. The event loop sleeps on the Wayland/control/compositor sockets and clock timeout; GDBus callbacks are serviced on the same host loop. Hyprland refreshes relevant snapshots on socket2 events, rather than polling every frame.

Live integration remains experimental. Check focus/grab, capture, input, output hotplug and third-party D-Bus behavior in the target compositor. Fractional scale, full IME/Compose, accessibility and all D-BusMenu edge cases remain incomplete. The optional [output views](output-view.md), [notification daemon](notifications-integration.md), [control widgets](control-center.md) and [video wallpapers](video-wallpaper.md) have separate integration guides. The layout icon reads the active workspace’s `tiledLayout` (or legacy `layout`) property. It shows a neutral dash if the compositor does not expose a recognized layout, not the global default. Niri retains workspace/title/layout, not full taskbar parity.

## Architecture

Blood owns the shell's domain models and growing share of production layout, input policy and UI composition. It is not a pure Blood binary: the current build deliberately retains native C interfaces and implementation where required by existing platform bindings or remaining migration work.

- `src/main.blood`, `shell_cli.blood`, `native_host.blood`, `shell_surfaces.blood`: process lifecycle, CLI, platform interface and surface routing
- `panel_model.blood`, `panel_outputs.blood`, `panel_paint.blood`, `popup_paint.blood`, `taskbar_policy.blood`: layout, placement, rendering orchestration and task policy
- `start_*`, `search.blood`, `fuzzy_search.blood`, `runner*`, `settings_*`, `semantic_icons.blood`, `motion.blood`: application/keyboard matching, editable state, settings policy and composition
- `editor*`, `clipboard_*`, `notifications*`, `control_center*`, `system_widgets*`, `agent_hub*`: component state, policies, interaction and native graphics composition
- `native/host.c`, `ui.c`, `config.c`, `taskbar.c`, and the other C adapters: remaining native event-loop, surface and input handling, Cairo/pixel primitives, text/icon/PNG processing, GLib/GIO data and persistence, compositor/IPC, system/D-Bus and process transport, and remaining UI implementation
- `lockscreen/`: separately compiled Blood logic and C Wayland/Cairo/XKB/PAM boundary; `plugin-sdk/runtime/`: separately compiled Blood policy and native sandbox/process boundary

Generated protocol files retain their upstream notices. No duplicate GUI framework is required. See [BENCHMARKS.md](../BENCHMARKS.md) for measured migration metrics and [native regression](design-review.md) for pixel comparisons. Remaining C is not claimed to be only a thin ABI.

## Screenshot tool

Optional dependencies: `sudo pacman -S --needed grim slurp wl-clipboard`. Use Print or the CLI. Screenshots are not a panel module; the obsolete screenshot module entry in older configuration files is ignored and removed on the next configuration save. Escape cancels region selection or editing without saving. No automatic clipboard copy unless explicitly enabled for a direct capture.

```sh
sangui screenshot edit region
sangui screenshot edit screen
sangui edit image.png
sangui screenshot region       # direct save without editor
sangui screenshot screen
sangui screenshot region --copy
./sangui --preview-screenshot screenshot.png
python3 tests/screenshot.py ./sangui
```

Files are written to XDG Pictures/Screenshots (fallback ~/Pictures/Screenshots), with unique timestamp/random suffix and PNG format. Failed captures remove the reserved file. In a Wayland session both region commands take one full grim snapshot **before** mapping the selection overlay, then crop the region from the frozen original-resolution pixels. Open Start, Quick Run, tray and panel pixels are present if they were visible at capture time. The editor overlay may subsequently take focus and dismiss those live menus, but their captured pixels are retained. The headless legacy grim/slurp adapter uses validated geometry arguments without shell interpolation. The preview does not take a screenshot.

Optional Hyprland Lua binds:

```lua
hl.bind("Print", hl.dsp.exec_cmd("sangui screenshot edit region"))
hl.bind("SHIFT + Print", hl.dsp.exec_cmd("sangui screenshot edit screen"))
```

Legacy:

```conf
bind = , Print, exec, sangui screenshot edit region
bind = SHIFT, Print, exec, sangui screenshot edit screen
```

Window-specific screenshots are deferred until output scale/transform and compositor window geometry can be tested reliably. Fake CLI fixtures verify argument boundaries, cancellation, unique paths, copy opt-in and cleanup without capturing a real display. Actual grim/slurp integration requires a supported Wayland screencopy session and remains unverified here.


### Tray management

The chevron opens the visible and hidden icon groups. Drag icons within a group or to the other group; dragging a visible bar icon onto its chevron hides it. Click to activate and right-click for the application's own actions. Items with stable SNI Id values retain their visibility and order after restart; unknown transient IDs stay visible until identified. Management is also accessible from Settings → Panel & Displays → Tray.

### Cursor positioning on Hyprland

Sangui uses the standard focus dispatcher. Hyprland's [current dispatchers](https://wiki.hypr.land/configuring/core/dispatchers/) do not document a per-focus no-warp option. If you want to disable compositor cursor warps globally, you can optionally set [cursor.no_warps](https://wiki.hypr.land/configuring/core/config-options/) in Hyprland Lua:

```lua
hl.config({ cursor = { no_warps = true } })
```

Legacy hyprland.conf: `cursor { no_warps = true }`. This affects other focus actions/keybindings too; Sangui does not write or temporarily toggle your compositor configuration.

### Annotation editor (experimental)

The editor opens in an independent native layer-shell overlay after an explicit screen capture, optionally with a frozen-frame region selection, or from a local PNG. The Blood state machine owns tool selection, grouped freehand strokes, undo/redo, and export. Use the toolbar to select pen, rectangle, arrow, opaque black redaction or text; click a palette color or cycle line width. For text, click the image, type, and press Enter. Save creates an original-resolution PNG in the configured screenshot directory (default Pictures/Screenshots). Save As uses the chosen portal or native file dialog and refuses to overwrite an existing file; Copy writes only a temporary image for wl-copy and removes it afterwards. Escape or Cancel closes the editor. Source capture uses a private temporary file. The running shell unlinks its frozen PNG before passing an anonymous file descriptor to the editor; stand-alone capture removes it immediately after loading. Opaque redaction is flattened into exported pixels; blur is not provided. Preview and exports share the same Cairo primitives. The editor does not save or copy without an explicit export.

Input frozen PNGs and overlay buffers have a bounded 256 MiB pixel-data limit. Each output uses its own logical-size selection overlay and scale; global selection maps directly to frozen source pixels, including signed coordinates across monitors. The editor supports pan/zoom without resampling the exported image. Actual pointer, focus, multi-monitor scale, clipboard and capture on a physical compositor require smoke testing. Synthetic fixture validation uses Python Pillow.

```sh
python3 tests/editor.py ./sangui
./sangui --preview-editor image.png preview.png
./sangui --editor-fixture image.png annotated.png
```

The two fixture commands operate on an existing input PNG and add deterministic sample marks; neither captures a display.

Start, Quick Run and tray/context popups use Hyprland's [focus-grab protocol](https://github.com/hyprwm/hyprland-protocols/blob/main/protocols/hyprland-focus-grab-v1.xml) if advertised. The compositor clears the grab on outside input and Sangui dismisses the popup. Pointer leave alone never dismisses it. Without the extension, layer-shell v4 on-demand keyboard focus closes a popup when focus is lost; older compositors may require Escape or the toggle hotkey. No full-screen pointer-intercepting overlay is installed. Actual Hyprland focus-grab and xdg settings behavior still need live verification.

### Surface transparency

The default **Soft** material uses a 96% opaque background and modest 10px popup corners. **Opaque** is fully solid within the surface shape. Foreground controls, text and icons retain their own opacity. Settings → Transparency changes the preset or individual surface opacity (65–100%). Selecting a preset resets individual overrides to its defaults. Old experimental Glass preset configurations migrate to Soft while retaining explicit opacity overrides. Screenshot and editor exports remain opaque. These are native premultiplied ARGB shared-memory surfaces.

If you explicitly want backdrop blur, enable it in your compositor (optional, Sangui never changes compositor configuration). Current [Hyprland Lua layer rules](https://wiki.hypr.land/configuring/core/rules/layer-rules/) can match Sangui's layer namespace:

```lua
hl.layer_rule({ match = { namespace = "^sangui$" }, blur = true, ignore_alpha = 0.1 })
```

For legacy hyprland.conf: `layerrule = blur, ^sangui$` and `layerrule = ignorealpha 0.1, ^sangui$`. Window blur for the independent Settings toplevel follows Hyprland's normal window blur settings; its app ID is `sangui.settings`. No screenshots of the desktop are taken for transparency.

### Desktop wallpaper and automatic palette

Settings → Appearance → Wallpaper includes **Pulse** (default selected preset) and **Pulse Angular**; place local JPEG/PNG/WebP files in `~/.config/sangui/wallpapers/` and reload to include them. Sangui searches for the built-in JPEGs under the executable's `assets/` directory, then XDG data directories under `sangui/wallpapers/`. When installing the binary separately, install `assets/pulse.jpg` and `assets/pulse-angular.jpg` to `~/.local/share/sangui/wallpapers/`.

Preview the selected image, then enable **Manage desktop wallpaper** to start Sangui's noninteractive Wayland background layer. Management is off by default, so an existing wallpaper service is not changed. See [Displays](output-view.md) and [video wallpapers](video-wallpaper.md) for output selection and fallback behavior. Disable the toggle to remove Sangui’s background surfaces.

Enable **Automatic wallpaper palette** to derive a neutral dark/light ramp and accent from downsampled wallpaper colors. Blood computes the dominant color and checks WCAG contrast for accent, normal and muted text. Samples are cached by file identity and modification time and refreshed only on selection/config reload. Grayscale uses a coral fallback; corrupt/missing images preserve the chosen fixed theme. Disable the toggle to restore that fixed theme.

For optional Hyprland theme export, use **Export Hyprland theme now**, or `sangui theme export`. Enable auto-export to regenerate on theme/palette changes. The two generated files are written atomically to `$XDG_CONFIG_HOME/sangui/generated/` (or `~/.config/sangui/generated/`). No instructions are injected into your compositor configuration and Sangui never invokes a reload.

Legacy hyprland.conf, manually include:

```conf
source = ~/.config/sangui/generated/hyprland-theme.conf
```

Current Lua config, manually include the absolute path using Hyprland's [require syntax](https://wiki.hypr.land/configuring/core/), for example:

```lua
require((os.getenv("XDG_CONFIG_HOME") or os.getenv("HOME") .. "/.config") .. "/sangui/generated/hyprland-theme.lua")
```

The active border uses a muted, contrast-checked focus role with a subtle tint from the actual palette, rather than the vivid logo accent. Custom manual themes may set `[colors] focus=#RRGGBB`; an explicit `[theme_export] active_border=#RRGGBB` overrides only the generated border. Invalid values fall back safely. Active/inactive borders and shadow colors use [documented Hyprland keys](https://wiki.hypr.land/configuring/core/config-options/) and fixed validated hexadecimal palette values; no unverified urgent-border option is emitted. Hyprland itself may notice changes to a file you have included. No automatic reload is performed by Sangui. Test actual compositor behavior on your version.

```sh
./sangui --preview-wallpaper wallpaper.png
./sangui --preview-wallpaper-settings wallpaper-settings.png
python3 tests/wallpaper.py ./sangui
```

Quick Run opens with a 60px input and expands its results within a fixed, transparent layer-shell envelope. Center, top and bottom positions preserve the field origin across results animation and context menus. Only painted material and the foreground menu are included in its input region. The socketpair mock verifies the actual layer requests and cursor roles, not a live compositor.

### Window hover previews

Hover a task for 350 ms by default. Change the preview delay in Settings → Panel & Displays → Behavior or set `[taskbar] preview_delay=350` (100–1000 ms). Sangui requests a single window frame only if Hyprland advertises both [toplevel-export v2](https://github.com/hyprwm/hyprland-protocols/blob/main/protocols/hyprland-toplevel-export-v1.xml) and [full 64-bit toplevel mapping](https://github.com/hyprwm/hyprland-protocols/blob/main/protocols/hyprland-toplevel-mapping-v1.xml) with wlr-foreign-toplevel handles. The complete window address must match, not its truncated low bits. Capture uses a private, bounded shm buffer on a separate connection, with a 500 ms deadline. It does not record, save, send or continuously refresh screenshots. The scaled thumbnail is discarded on hover leave/click or target change. Unsupported protocol/format, timeout, or idle pinned launcher uses the clearly labeled title/icon tooltip instead. The preview popup has no keyboard focus or input region. Actual compositor capture and tooltip placement have not been live-tested in the development sandbox.


The tray shows 18px icons in compact 26px panel slots. The chevron opens only hidden items in a fitted grid just above the button, without a reserved label footer. Both visible and hidden items have separate delayed tooltips sized to their measured label. Drag a visible icon to the chevron to hide it; drag a hidden icon onto the tray area of the panel to show it. In the hidden grid, arrow keys select, Enter activates and Space moves the selected item to the panel. Ordering and visibility persist by SNI identity. Cross-surface drag uses the Wayland implicit pointer grab and still needs live compositor verification.


Search and shortcut text fields use Unicode byte-safe Blood editing state, with a pointer-positioned caret, Shift-selection, Ctrl+A, Ctrl+Backspace, Home/End, Delete and Left/Right. Arrows navigate application results after moving focus away from the search field. The screenshot editor's text tool has the same input behavior. Right-click an application, choose Edit shortcut, and edit Aliases (comma-separated, up to eight, with individual remove buttons). The aliases affect both Start and Quick Run and never rewrite the system desktop file. The blinking text caret is visible only while an editable field is focused, and becomes steady under reduced motion. Pointer cursors use cursor-shape-v1 when available, or a lazily loaded Wayland cursor theme; interactive controls, text entry, drag, and resize use separate roles. The renderer reuses measured input advances; frame damage is limited to changed pixels where two distinct shared buffers are available.

## License

Sangui's original code and assets are licensed under [WTFPL v2](../LICENSE) (SPDX: WTFPL). Third-party and generated protocol files remain under their respective licenses; see [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).


### Tray startup and troubleshooting

Start the Sangui daemon before Discord or other Electron applications in the compositor's startup configuration. Electron may fall back to a legacy XEmbed icon if no StatusNotifierHost is present at startup. Sangui supports the KDE and freedesktop SNI interfaces and does not implement a legacy XEmbed bridge; if Discord started first, fully exit and reopen it once Sangui is running. Sangui joins an existing watcher rather than replacing it, retries bounded transient item-property failures, checks the real item sender, and puts Passive items in the hidden grid unless explicitly shown.

Inspect registration on a running Hyprland session:

```sh
busctl --user get-property org.kde.StatusNotifierWatcher /StatusNotifierWatcher org.kde.StatusNotifierWatcher RegisteredStatusNotifierItems
busctl --user list | grep -Ei 'discord|StatusNotifier|indicator'
busctl --user monitor org.kde.StatusNotifierWatcher
```

For a listed entry, substitute its service and object path:

```sh
gdbus call --session --dest SERVICE --object-path OBJECT --method org.freedesktop.DBus.Properties.GetAll org.kde.StatusNotifierItem
gdbus call --session --dest SERVICE --object-path OBJECT --method org.freedesktop.DBus.Properties.GetAll org.freedesktop.StatusNotifierItem
```

A missing list entry means the application has not registered an SNI item, not that its icon was drawn incorrectly. See the [SNI specification](https://specifications.freedesktop.org/status-notifier-item/latest-single/) and [Electron Tray documentation](https://www.electronjs.org/docs/latest/api/tray). Live user-session D-Bus/compositor integration remains unverified.


## Optional secure lock screen

The separate [locker](../lockscreen/README.md) is not built or enabled by the default shell install. It requires the system PAM development package, a compositor supporting `ext-session-lock-v1`, an administrator-reviewed local PAM service, and a tested recovery path.

```sh
# Arch/CachyOS: package-managed PAM service, normal user, prompts before install
./lockscreen/install-pam-arch.sh
(cd lockscreen && blood build --release -o ../sangui-lock)
install -Dm755 sangui-lock "$HOME/.local/bin/sangui-lock"
sangui-lock --test-auth
sangui lock --check
```

Only after a successful explicit auth probe, reviewing the separate [security and verification guidance](../lockscreen/README.md#secure-lock-experimental) and testing in a disposable session, invoke `sangui lock`. Settings → Security & Plugins → Lock screen manages the shared `[lockscreen]` configuration and lets you enable a Start action after the prerequisite check. No default lock binding, no runtime PAM writes, no automatic lock or fallback overlay. The optional Arch package refuses an existing service; other distributions require administrator-reviewed policy. Actual PAM password authentication and a real compositor lock have not been verified.

### Displays

Choose a primary connector or Automatic and optionally show the panel on all displays. See [per-output panels](output-view.md) for configuration, fallback and native protocol tests.

For the pure Settings option/label/step ABI fixture, link the verbatim Blood
policy library (also includes Start geometry, taskbar grouping and clipboard metadata for native host fixtures):

```sh
sh tests/build_blood_test_abi.sh /tmp/libsangui-blood-abi.a
cc tests/settings_policy_test.c native/{settings_controls,config}.c /tmp/libsangui-blood-abi.a $(pkg-config --cflags --libs glib-2.0) -lm -pthread -ldl -o /tmp/settings-policy-test
/tmp/settings-policy-test
```

The stable control code-to-label/step mapping lives in
`src/settings_policy.blood`; dynamic output, background and animation values,
configuration reads/writes and provider validation remain native. No file
picker default or configuration schema changes accompany that migration.
