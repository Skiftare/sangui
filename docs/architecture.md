# Architecture

Blood owns the shell's domain models and growing share of production layout, input policy and UI composition. It is not a pure Blood binary: the current build deliberately retains native C interfaces and implementation where required by existing platform bindings or remaining migration work.

- `src/main.blood`, `shell_cli.blood`, `native_host.blood`, `shell_surfaces.blood`: process lifecycle, CLI, platform interface and surface routing
- `panel_model.blood`, `panel_outputs.blood`, `panel_paint.blood`, `popup_paint.blood`, `taskbar_policy.blood`: layout, placement, rendering orchestration and task policy
- `start_*`, `search.blood`, `fuzzy_search.blood`, `runner*`, `settings_*`, `semantic_icons.blood`, `motion.blood`: application/keyboard matching, editable state, settings policy and composition
- `editor*`, `clipboard_*`, `notifications*`, `control_center*`, `system_widgets*`, `agent_hub*`: component state, policies, interaction and native graphics composition
- `src/host_policy.blood`, `host_pages_paint.blood`, `chooser_policy.blood`, `chooser_paint.blood`: fixed and dynamic Settings pages, designer placement/drop policy, navigation/action routing, shortcut and picker composition, motion and keyboard/pointer geometry
- `config-policy/`: one checked Blood package shared by the shell and Pulse Lock for widget schema/constructor edits, undo and config validation, theme colors, motion and preference settings, durable alias/pin/tray/Places list rules
- `src/service_policy.blood`, `resource_parse.blood`, `tray_policy.blood`, `icon_policy.blood`, `agent_transport_policy.blood`: bounded IPC/resource/media/tray/notification/ACP domain policies and image metadata validation
- `src/clipboard_ui.blood`, `semantic_settings_policy.blood`, `semantic_settings_paint.blood`: clipboard composition and icon Settings focus, hit, scroll, dropdown and paint policy; private clipboard payloads and native icon/pixel primitives stay in C
- `native/host.c`, `ui.c`, `config.c`, `taskbar.c`, and the other C adapters: remaining native event-loop, surface and input handling, Cairo/pixel primitives, text/icon/PNG processing, GLib/GIO data and persistence, compositor/IPC, system/D-Bus and process transport, and remaining UI implementation
- `lockscreen/`: separately compiled Blood logic and C Wayland/Cairo/XKB/PAM boundary; `plugin-sdk/runtime/`: separately compiled Blood policy and native sandbox/process boundary

Generated protocol files retain their upstream notices. No duplicate GUI framework is required. See [benchmarks](benchmarks.md) for measured migration metrics and [native regression](design-review.md) for pixel comparisons. Remaining C is not claimed to be only a thin ABI.
