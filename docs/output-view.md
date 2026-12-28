# Per-output panel view

The existing single compositor event connection owns canonical client,
workspace and monitor snapshots. Hyprland's JSON monitor, workspace and
client responses supply the numeric monitor ID, connector name, per-output
active workspace and client workspace ID; monitor add/remove and workspace
events refresh these once through the existing coalesced event path. Niri's
workspace snapshots supply output names and the workspace active on each
output; its activation events update that output even when keyboard focus
remains elsewhere. No panel-specific request or polling loop is created.

Before a panel or panel-owned popup is drawn, sized, hit-tested or handles
input, select its physical output connector with
`ipc_view_output(connector)`. It copies the connector name and returns
1 only for a known compositor output. This is a UI-thread scoped selection:
switch it before the next panel or its popup performs any such work and
use `ipc_view_output(NULL)` for global operations.

* `ipc_count(), ipc_active(), ipc_label(), ipc_focus()` refer to the current
  output's workspace view. The globally focused output's title/layout is
  returned only on that output, avoiding a misleading secondary-panel state.
* `ipc_task_count(), ipc_task_index(), ipc_task_address()` and other IPC
  client metadata retain canonical indices. `ipc_task_on_output()` and
  `ipc_task_active_on_output()` test membership and local active state
  against the selected output. The view revision tracks snapshot/context
  changes; it is not an output ID.
* `taskbar_count/find/key/token/address/member_title/windows/active/attention`
  and activation/icon routines use view-local group and member indices.
  All regular mapped non-hidden clients on the selected monitor participate
  across its workspaces, not just its active workspace.
* Pins remain visible on every output, group token identity and ordering
  remain shared, and reordering visible keys applies to the canonical list.
  A pinned app without a window on this monitor launches normally rather
  than focusing a remote group member.
* Unknown connector or unavailable monitor inventory uses the old global
  compatibility view. Missing per-client ownership falls back to
  the workspace owner and otherwise remains visible to prevent losing an
  accessible window. Ambiguous active client state is displayed only on the
  monitor reported globally focused. A known monitor lacking its active
  workspace metadata draws no active workspace highlight.
* Callers carrying a taskbar member index across an event or output change
  must instead retain the stable group token/key and exact member address,
  and revalidate the selected output/context before dispatch.

Canonical grouping, stable pin-slot ordering, compact per-output membership,
and focus-next/no-op/launch policy now execute synchronously in Blood via the
bounded taskbar policy ABI. C only resolves desktop identities and owns
native icon, IPC and config transport. The projection is cached by the
existing IPC/task revisions and scans the bounded client/group arrays.

The explicit C fixture links this exact Blood policy and uses synthetic JSON
and temporary pins, no compositor connection or user windows:
```sh
sh tests/service_policy_native.sh
```
## Display selection

Settings → Panel & Displays → Displays selects the primary output by connector name, or Automatic
(first available). “Panel on all displays” creates independent bottom layer
surfaces, each reserving its own 40 logical pixels. Both settings persist in
`config.ini`:

```ini
[panel]
primary-output=DP-2
all-outputs=true
```

A missing selected connector falls back to an available display without
rewriting the saved preference; hotplug and registry removal reconcile only
changed surfaces. Integer scale is taken from each surface's entered output.
The layer popup follows the panel that opened it; the settings window is an
independent normal toplevel. CLI menu toggles target the primary panel.
The tray, clipboard data-control adapter, compositor IPC, media and metric
services are session-owned; each panel has its own layout, input and drag
state, and only the union of enabled metric demand is sampled.

The native transport fixture uses four independent socketpairs, verifies actual
layer requests, mixed-scale Cairo buffers, a popup on the second output, and
registry removal/reappearance/rename while retaining the other panel:

```sh
sh tests/build_blood_test_abi.sh /tmp/libsangui-blood-abi.a --host
cc tests/panel_outputs_test.c $(find native -maxdepth 1 -name '*.c' ! -name host.c | sort) \
  clipboard/native/{history,wayland,panel,thumbnail,ext-data-control-v1-protocol}.c \
  $(pkg-config --cflags --libs wayland-client wayland-cursor xkbcommon cairo gio-unix-2.0 json-c gdk-pixbuf-2.0) \
  /tmp/libsangui-blood-abi.a -Wl,--wrap=wl_display_connect -lm -pthread -ldl -o panel-outputs-test
python3 tests/mock_panel_outputs.py ./panel-outputs-test
```

Physical compositor hotplug and fractional scaling require a live Hyprland
session. The socketpair fixture exercises protocol requests and buffers, not
physical outputs. Niri workspace projection is covered by the native IPC
fixture; its live task list is not yet implemented.
