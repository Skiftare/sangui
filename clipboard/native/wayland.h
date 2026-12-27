#ifndef SANGUI_CLIP_WAYLAND_H
#define SANGUI_CLIP_WAYLAND_H
#include "history.h"
#include <wayland-client.h>
#include <poll.h>
struct clip_wayland;
struct clip_wayland *clip_wayland_open(struct wl_registry *,struct wl_seat *,uint32_t ext_global,struct clip_history *);
void clip_wayland_close(struct clip_wayland *);
bool clip_wayland_available(const struct clip_wayland *);
void clip_wayland_clear(struct clip_wayland *);
bool clip_wayland_restore(struct clip_wayland *,uint64_t id,uint64_t now);
/* Called with the shell's monotonic clock, before/after each Wayland dispatch.
 * Include returned fds in the main poll; no separate thread or polling loop. */
size_t clip_wayland_fds(const struct clip_wayland *,struct pollfd out[2]);
uint64_t clip_wayland_deadline(const struct clip_wayland *,uint64_t now);
bool clip_wayland_tick(struct clip_wayland *,uint64_t now);
#endif
