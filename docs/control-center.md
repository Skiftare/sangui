# Compact control widgets

Blood owns the control state, explicit pointer-hit actions, status labels,
OSD transition/deadline, and Cairo-host UI. Linux transport is
`native/control_center.c`; it requires only the existing GIO/GLib dependencies.
Optional commands: WirePlumber's `wpctl`, PulseAudio-compatible `pactl`
for event subscription, and `brightnessctl` for brightness changes. No
commands execute when controls are not requested, apart from explicitly
enabled caffeine holding its descriptor.

## Constructor/host integration

- Register module IDs `battery` (default on), `audio`, `brightness`, `wifi`,
  `bluetooth`, `caffeine` (optional/off initially). Battery and clock are
  distinct. Use 66 logical pixels per control or 28 for icon-only (draw
  `cc_draw_bar(h, snapshot, kind, x, width)`). All call kinds are
  `CC_BATTERY=0, CC_AUDIO=5, CC_BRIGHTNESS=7, CC_WIFI=8, CC_BLUETOOTH=9,
  CC_CAFFEINE=4`. Do not register night-light or privacy indicators yet.
- Add `native/control_center.c` to `package.blood`, include
  `control_center.h` in host, add the `CcHost` effect to the root `run`
  and its `provide`. Activate the default GLib context in native wait
  for `tray_active() || sangui_shm_cc_active()` (union with media,
  notifications and other receivers).
- Track one snapshot `[i32;12]` starting at `cc_empty()`. Compute the
  OR of `cc_mask(kind)` over visible tiles/open control surfaces;
  additionally keep caffeine's mask bit while its inhibitor is active
  and retain audio/brightness bits if opt-in OSD is enabled.
  Once an actual visibility transition occurs, call `CcHost.enable(mask)`.
  On wake compare `CcHost.revision()` then `cc_snapshot()` and redraw
  only if changed. When opening a popup, explicitly
  `CcHost.refresh(cc_mask(kind))` to obtain fresh observed state.
- Create the same native anchored popup surface as other modules, sized
  `CC_WIDTH=300` × `cc_height(kind)`. Call `cc_draw(handle, snapshot, kind,
  failed)`. On a real pointer click use `cc_click(snapshot,kind,x,y)`;
  only nonnegative action fields may be passed to
  `CcHost.action(action.field,action.value)`. A -1 result displays
  “Denied” with the observed state unchanged; refresh the snapshot after
  any action. Never apply optimistic UI state.
- OSD: initialize `cc_osd_new()`. On revision, call
  `cc_osd_step(osd,old_snapshot,new_snapshot,monotonic_ms)` only if OSD
  opt-in enabled. On expiry call with unchanged snapshots to clear it.
  `kind>=0` draws a noninteractive 300×70 native surface via
  `cc_draw_osd`, ending at `until` (1200ms after observed change).
  First discovery does not show an OSD. If user has no `pactl` event stream,
  existing volume hotkey handlers should call `CcHost.refresh(2)`;
  likewise backlight keys may call `CcHost.refresh(4)` for drivers that
  do not generate file-change events. Never add continuous polling.
- On actual shutdown call `CcHost.enable(0)`, which cancels subscriptions,
  ends the optional pactl child process, and closes the inhibitor FD.

## Capabilities and limits

Negative means unavailable, not off or zero. Battery reads UPower's
DisplayDevice IsPresent, Percentage and State; PPD reads advertised
Profiles and ActiveProfile through the current or legacy D-Bus service.
A desktop without a battery can still have a supported power profile.
NetworkManager radio state is explicitly labeled Wi-Fi radio: it is not
a connected SSID, scan or connection picker and never accesses passwords.
BlueZ controls the first lexicographically sorted available adapter's
Powered property only. No pairing or device scanning takes place.
Caffeine obtains a logind Inhibit idle:sleep block descriptor on explicit
on; this is a real inhibitor, not guaranteed against policy override.
Process exit closes the descriptor even if graceful shutdown is skipped.

Audio queries the current default sink with wpctl. It accepts 0–100%
volume and mute; amplified levels above 100% are represented at the 100%
end of this bounded control. One pactl subscribe child is active only with
audio demand; sink/server events coalesce for 100ms. The adapter does not
claim device-level PipeWire recording status. Brightness reads the first
usable kernel backlight's current/max sysfs properties and uses explicit
brightnessctl arguments (1–100%, never intentionally sets a black screen).
A file monitor and explicit refresh provide best-effort event delivery;
not all drivers emit useful events. No screen gamma/night-light or
mic/camera/screenshare indicator is exposed because a functioning backend
has not been verified. This is intentionally not a false off state.
Local D-Bus calls use no service auto-start and a 500ms call deadline;
optional subprocesses get a 600ms execution bound. No network access.

## Tests and fixture preview

Use the usual `blood check` / `blood test`. Strict transport checks:

```sh
cc -std=c17 -Wall -Wextra -Werror native/control_center.c tests/control_center_test.c \
  $(pkg-config --cflags --libs gio-unix-2.0) -o /tmp/cc-test
/tmp/cc-test
cc -std=c17 -Wall -Wextra -Werror native/control_center.c tests/control_center_process_test.c \
  $(pkg-config --cflags --libs gio-unix-2.0) -o /tmp/cc-process
python3 tests/control_center_process.py /tmp/cc-process
cc -std=c17 -Wall -Wextra -Werror native/control_center.c tests/control_center_bus_test.c \
  $(pkg-config --cflags --libs gio-unix-2.0) -o /tmp/cc-bus
timeout 10 dbus-run-session -- /tmp/cc-bus
```

The D-Bus test supplies a private fake logind service with a real pipe
descriptor so it cannot change the owner's system. A restricted environment
may deny Unix sockets; run on a developer machine in that case.
The fixture renderer uses the real native host, with only hard-coded
illustrative state: add the CLI branch `if args.len()==3 &&
args[0]=="--preview-control-center" { return cc_preview(args[2],
ShmHost.parse_int(std.bytes.of_str(args[1]))) }`. It never acquires
an inhibitor or touches local system settings. All additions use the
repository license and existing linked GLib/GIO libraries; optional
system executables are not bundled.
