# Clipboard component
Build with Blood 0.0.25, Wayland client and Cairo. For tests only, Wayland server headers/library and C compiler are needed.
```sh
cd clipboard
blood check
blood test
blood build --release -o sangui-clipboard
./sangui-clipboard --preview preview.png
cc -std=c17 -Wall -Wextra tests/history_test.c native/history.c -o /tmp/clip-history-test
/tmp/clip-history-test
cc -std=c17 -Wall -Wextra tests/mock_wayland.c native/history.c native/wayland.c native/ext-data-control-v1-protocol.c -lwayland-client -lwayland-server -o /tmp/clip-wire-test
/tmp/clip-wire-test
```
The preview is real native rendering of hardcoded fixtures. The mock test uses a newly created socketpair and child Wayland server, never a desktop connection.

## Integration
No process or second display connection is required. Add `native/history.c`, `native/wayland.c`, `native/panel.c`, and `native/ext-data-control-v1-protocol.c` from this component to the shell package's native sources, and the `sangui_clip_*` FFI symbol pattern. Include `src/model.blood` and `src/ui.blood` in the shell's Blood sources (not `src/main.blood`, the standalone preview entry). Have the root Blood entry provide `ClipboardHost` with its existing services.

- Initialize `struct clip_history history={0}` disabled. Track the advertised global ID for `ext_data_control_manager_v1` and selected seat. Only after explicit user opt-in call `clip_enable(&history,true)` and `clip_wayland_open(registry,seat,global,&history)`. Do not bind a data-control device until that point. On disable, registry removal, seat change or shutdown close first, then disable and clear. No ext-data-control global means unavailable; no legacy focused-clipboard workaround. This version does not implement zwlr_data_control fallback.
- Include `clip_wayland_fds` in the existing poll set and use `clip_wayland_deadline` to clamp the wait; call `clip_wayland_tick(now_ms)` around dispatch and rerender an open popup on changes. Use monotonic milliseconds. No polling required at idle.
- Open a shell layer popup at 360×404 on an explicit action. Call `clip_panel_open(&history,adapter,roles)` (roles: background, raised, text, muted, accent, line, selected) and `clip_panel_begin(panel,cairo_context)` for each frame; pass panel handle (u64) to Blood `clipboard_draw`. Destroy panel and discard query immediately on close.
- Pointer press handlers must be called only on completed deliberate clicks within the open popup. Blood `clip_action(x,y,width,count)` maps coordinates to actions; pass this to `clip_panel_action(panel,action,now_ms)`. Negative return means close; 1 repaint; 2 open opt-in settings; 3 focus the shell's native text entry. Feed UTF-8 search edits to `clip_panel_query`. Up/Down use `clip_move(clip_panel_selected(...),delta,clip_panel_count(...))` plus `clip_panel_select`; Enter action 5, Escape action 4. Pin/Delete are distinct row controls; only image preview action displays a bounded thumbnail. Existing text-entry handler can provide native shortcuts. No automated paste or app focus manipulation.
- Keep clipboard module absent by default; expose its opt-in/privacy setting explicitly. The title opens settings, never silently enables capture. Pause/clear when session lock begins (if shell has such notification); disabling is the reliable way to prevent sensitive strings being recorded.
- Pins share the same 30-minute expiry and byte limits. Clipboard ownership created by explicit restore is torn down on timeout/clear/disable. It is not disk persistence. Real source applications, password-field state and clipboard privacy flags are not generally exposed by ext-data-control; marked sensitive MIME offers are rejected before requesting any bytes but unmarked secrets cannot be detected reliably.
- Text and PNG only; reject invalid UTF-8, MIME hints and oversized payloads; a PNG thumbnail is decoded only on explicit preview with dimensions constrained to 2048×2048. No disk history, network or clipboard content logs. A byte-copy temporarily held for receiving/sending is bounded separately; history itself is limited to 8 MiB.
- Protocol XML and generated bindings retain their permissive notices in the files; other component code follows repository WTFPL.

Production compositor support, seat hotplug, keyboard focus and shell integration should be checked in a live Wayland session. The standalone command intentionally cannot connect to a real clipboard.
