# Optional video wallpapers

Default wallpaper stays static **Pulse**; enabling managed wallpaper alone does
not start a video. A video is an explicit per-output selection, not global
desktop configuration. No package installation or network fetch is performed.
The optional executable is discovered in absolute PATH directories, and
Sangui owns one foreground player per connected output. If mpvpaper is absent,
the file is invalid, spawning fails, or the child exits, keep the static
wallpaper visible. There is no automatic restart loop; reselect, retry, or
reconnect the output to try again.

## Settings design / host contract

Keep the existing static wallpaper/settings pane. Its compact video card has:

- Output picker: exact compositor-reported connector names only (e.g. DP-1,
  HDMI-A-1); do not use output order, wildcard, or “ALL”.
- Mode: Static / Local video (explicit activation). Static remains default.
- Video: local absolute path picker, cancel leaves selection unchanged.
  Supported containers: MP4/MOV/M4V, MKV/WebM, AVI and OGV.
- Poster: optional local image used for fallback and automatic palette. If
  absent or invalid, use the existing selected static wallpaper and its seven
  theme roles. Never sample video frames for colors.
- Hardware decoding: optional safe automatic decoding (off by default).
- Status: Static, unavailable, invalid path/output, failed, or “Player running
  (unverified)”; optional Retry action increments the selection revision.

Video is always muted and loops the file. No arbitrary player flags, URL input,
playlists or script options. The fixed input options disable user mpv config,
scripts and ytdl, force a local media demuxer/container and whitelist only the
file protocol in libavformat. No third-party player code is bundled. Video
decoding consumes CPU/GPU and memory while active; select Static to terminate
the decoder. Hardware decoding may reduce CPU usage but is hardware/driver
dependent. Fullscreen/idle auto-pause is **not implemented**: mpvpaper's
heuristics vary by compositor, so no claimed pause state or unsupported toggle.

Persist selections in the application-owned INI under output-keyed sections
(e.g. `[wallpaper-video DP-1]`: enabled=false, file=..., poster=..., hwdec=false).
No compositor config edits. In the integration host:

1. Link `native/video_process.c` using the existing `sangui_shm_*` FFI whitelist.
   Store one Blood `VideoState` per exact output name. Initially `video_new()`.
   Use the xdg-output name callback (or wl_output.name with v4+) to enumerate
   connected outputs; do not infer names from display descriptions.
2. Keep the existing static background as a lower layer (or redraw/reopen it
   after a child exits); mpvpaper places its own surface on the background
   layer, so layer ordering must be live-tested on the target compositor.
   Unsupported layer shell/compositor means static fallback.
3. On a committed selection change, output connect/disconnect, managed toggle,
   or active player timer, call
   `video_reconcile(state,managed,connected,enabled,revision,output,path,hwdec)`.
   Only increment revision for this selection's committed changes/Retry, not
   unrelated config or per-frame updates. Explicit disable/disconnect resets
   the state. Store the returned state; never retain earlier copies of a live
   handle or close the same handle twice.
4. Use `video_wait_ms(state)` to combine a 1000ms health check with the existing
   main event loop **only while a player exists**. It returns -1 for static and
   failed states. It checks child liveness, not visual playback; no claim that
   a running process rendered frames. Avoid global waitpid(-1)/SIGCHLD ignoring;
   the ABI owns its own exact child/pidfd.
5. On shutdown/removed output call `video_stop(state)`; store the returned
   state or remove it. Its owned PID gets TERM then bounded KILL if needed;
   Linux parent-death signal also prevents an orphan on abrupt shell exit.
   Do not kill unrelated mpvpaper processes by name.
6. Use `video_status_label(state.phase)` for the native settings row.
   `video_palette_source(enabled,poster,static_image)` chooses the explicitly
   selected absolute poster or static source; the existing image decoder must
   validate a poster and fall back to the static source on failure. Refresh
   palette on saved selection/image changes only.

## Verification

Run `python3 tests/video_wallpaper.py` for strict C compilation and fake backend
process tests (no running compositor needed), plus `blood test` for fixed
command generation, per-output matching, retry/disable state and palette policy.
Real Wayland video frame rendering and layer ordering require a compatible
compositor and installed mpvpaper; fake tests do not establish this.

The Blood native card and hit-test are in `src/video_wallpaper_ui.blood`
(`video_card_draw`, `video_card_hit`, `preview_video_wallpaper`); the
integration host routes picker/confirmation actions and supplies short file
labels and actual phase. The preview fixture is explicitly sample state, not
live wallpaper playback. Add `VideoHost` to the root service provide list and
to any host functions invoking lifecycle methods. The shell's existing
`ShmHost` is used for painting; no additional renderer dependency.
