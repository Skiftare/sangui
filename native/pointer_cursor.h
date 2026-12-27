#ifndef SANGUI_POINTER_CURSOR_H
#define SANGUI_POINTER_CURSOR_H
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <stdint.h>
enum {POINTER_DEFAULT=1,POINTER_HAND=4,POINTER_CROSSHAIR=8,POINTER_TEXT=9,POINTER_GRAB=16,POINTER_GRABBING=17,POINTER_E=18,POINTER_N=19,POINTER_NE=20,POINTER_NW=21,POINTER_S=22,POINTER_SE=23,POINTER_SW=24,POINTER_W=25};
struct pointer_cursor {
 struct wl_proxy *manager,*device;
 struct wl_surface *surface;
 struct wl_cursor_theme *theme;
 uint32_t serial,last_serial;
 int shape,scale,theme_scale;
};
void pointer_cursor_bind(struct pointer_cursor*,struct wl_registry*,uint32_t,uint32_t);
void pointer_cursor_update(struct pointer_cursor*,struct wl_compositor*,struct wl_shm*,struct wl_pointer*,int,int);
void pointer_cursor_leave(struct pointer_cursor*);
void pointer_cursor_detach(struct pointer_cursor*);
void pointer_cursor_destroy(struct pointer_cursor*);
#endif
