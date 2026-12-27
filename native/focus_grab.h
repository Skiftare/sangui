#ifndef SANGUI_FOCUS_GRAB_H
#define SANGUI_FOCUS_GRAB_H
#include <wayland-client.h>
extern const struct wl_interface sangui_focus_manager_interface;
struct wl_proxy *focus_grab_start(struct wl_proxy *manager,struct wl_surface *surface,void (*cleared)(void*,struct wl_proxy*),void *data);
void focus_grab_destroy(struct wl_proxy *grab);
void focus_manager_destroy(struct wl_proxy *manager);
#endif
