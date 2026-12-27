#define _GNU_SOURCE
#include <cairo/cairo.h>
#include <wayland-client.h>
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <errno.h>
#include <xkbcommon/xkbcommon.h>
#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>
#include "ipc.h"
#include "control.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <stdio.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/* The protocol and pixel operations live here; Blood owns the panel model,
 * layout, colors, button hit-testing, clock and event loop. No GPU runtime. */
enum { CLOSED = 1, REDRAW = 2, CLICK = 4, KEY = 8, BUFFER_COUNT = 2, OUTPUT_COUNT = 16 };
struct host;
struct buffer {
    struct host *owner;
    struct wl_buffer *wl;
    cairo_surface_t *image;
    void *pixels;
    size_t bytes;
    int w, h, stride;
    bool busy;
};
struct output {
    struct host *owner;
    struct wl_output *wl;
    uint32_t name;
    int scale;
    bool entered;
};
struct host {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct zwlr_layer_shell_v1 *layer_shell;
    struct zwlr_layer_surface_v1 *layer;
    struct wl_surface *surface;
    struct wl_seat *seat;
    struct wl_pointer *pointer;
    struct wl_keyboard *keyboard;
    struct xkb_context *xkb;
    struct xkb_keymap *keymap;
    struct xkb_state *keys;
    bool menu;
    int mode;
    int keycode;
    char query[256];
    GList *apps;
    GAppInfo *results[9];
    int result_count, selected;
    uint32_t seat_name;
    struct output outputs[OUTPUT_COUNT];
    struct buffer buffers[BUFFER_COUNT];
    struct buffer *drawing;
    cairo_t *cr;
    int width, height, scale, bar_height;
    int px, py, click_x, click_y;
    unsigned pending;
    bool configured, waiting, inside;
};
static struct host *host(uint64_t h) { return (struct host *)(uintptr_t)h; }
static void recompute_scale(struct host *s) {
    int scale = 1;
    for (int i = 0; i < OUTPUT_COUNT; ++i)
        if (s->outputs[i].entered && s->outputs[i].scale > scale) scale = s->outputs[i].scale;
    if (s->scale != scale) { s->scale = scale; s->pending |= REDRAW; }
}
static void output_geometry(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t sp, const char *make, const char *model, int32_t transform) {
    (void)d; (void)o; (void)x; (void)y; (void)pw; (void)ph; (void)sp; (void)make; (void)model; (void)transform;
}
static void output_mode(void *d, struct wl_output *o, uint32_t flags, int32_t w, int32_t h, int32_t refresh) { (void)d; (void)o; (void)flags; (void)w; (void)h; (void)refresh; }
static void output_done(void *d, struct wl_output *o) { (void)o; recompute_scale(((struct output *)d)->owner); }
static void output_scale(void *d, struct wl_output *o, int32_t scale) {
    (void)o;
    struct output *out = d;
    out->scale = scale > 0 && scale <= 8 ? scale : 1;
    recompute_scale(out->owner);
}
static const struct wl_output_listener output_listener = { .geometry = output_geometry, .mode = output_mode, .done = output_done, .scale = output_scale };
static void surface_output(struct host *s, struct wl_output *wl, bool entered) {
    for (int i = 0; i < OUTPUT_COUNT; ++i)
        if (s->outputs[i].wl == wl) s->outputs[i].entered = entered;
    recompute_scale(s);
}
static void surface_enter(void *d, struct wl_surface *wl, struct wl_output *o) { (void)wl; surface_output(d, o, true); }
static void surface_leave(void *d, struct wl_surface *wl, struct wl_output *o) { (void)wl; surface_output(d, o, false); }
static const struct wl_surface_listener surface_listener = { .enter = surface_enter, .leave = surface_leave };
static void configure(void *d, struct zwlr_layer_surface_v1 *layer, uint32_t serial, uint32_t w, uint32_t h) {
    struct host *s = d;
    zwlr_layer_surface_v1_ack_configure(layer, serial);
    /* Compositor chooses width when both horizontal edges are anchored. */
    if (w == 0 || w > 16384 || h > 1024) { s->pending |= CLOSED; return; }
    s->width = (int)w;
    s->height = h ? (int)h : s->bar_height;
    s->configured = true;
    s->pending |= REDRAW;
}
static void layer_closed(void *d, struct zwlr_layer_surface_v1 *l) { (void)l; ((struct host *)d)->pending |= CLOSED; }
static const struct zwlr_layer_surface_v1_listener layer_listener = { .configure = configure, .closed = layer_closed };
static void pointer_enter(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y) {
    (void)p; (void)serial;
    struct host *s = d;
    s->inside = surface == s->surface;
    s->px = wl_fixed_to_int(x); s->py = wl_fixed_to_int(y);
}
static void pointer_leave(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *surface) { (void)p; (void)serial; (void)surface; ((struct host *)d)->inside = false; }
static void pointer_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
    (void)p; (void)t;
    struct host *s = d;
    s->px = wl_fixed_to_int(x); s->py = wl_fixed_to_int(y);
}
static void pointer_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t, uint32_t button, uint32_t state) {
    (void)p; (void)serial; (void)t;
    struct host *s = d;
    if (s->inside && button == 0x110 && state == WL_POINTER_BUTTON_STATE_RELEASED) {
        s->click_x = s->px; s->click_y = s->py; s->pending |= CLICK;
    }
}
static void pointer_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t axis, wl_fixed_t value) { (void)d; (void)p; (void)t; (void)axis; (void)value; }
static const struct wl_pointer_listener pointer_listener = { .enter = pointer_enter, .leave = pointer_leave, .motion = pointer_motion, .button = pointer_button, .axis = pointer_axis };
static void keymap(void *d, struct wl_keyboard *k, uint32_t format, int fd, uint32_t size) {
    (void)k; struct host *s=d;
    if (format!=WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || !size || size>16*1024*1024) { close(fd); return; }
    char *map=mmap(NULL,size,PROT_READ,MAP_PRIVATE,fd,0); close(fd);
    if(map==MAP_FAILED) return;
    if(!s->xkb) s->xkb=xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *km=s->xkb && map[size-1]==0 ? xkb_keymap_new_from_string(s->xkb,map,XKB_KEYMAP_FORMAT_TEXT_V1,XKB_KEYMAP_COMPILE_NO_FLAGS):NULL;
    munmap(map,size);
    if(!km) return;
    if(s->keys) xkb_state_unref(s->keys);
    if(s->keymap) xkb_keymap_unref(s->keymap);
    s->keymap=km; s->keys=xkb_state_new(km);
}
static void key_enter(void *d, struct wl_keyboard *k,uint32_t serial,struct wl_surface *surf,struct wl_array *keys){(void)d;(void)k;(void)serial;(void)surf;(void)keys;}
static void key_leave(void *d,struct wl_keyboard *k,uint32_t serial,struct wl_surface *surf){(void)k;(void)serial;(void)surf; struct host*s=d;if(s->menu)s->pending|=CLOSED;}
static void key_event(void*d,struct wl_keyboard*k,uint32_t serial,uint32_t time,uint32_t key,uint32_t state){
    (void)k;(void)serial;(void)time;struct host*s=d;
    if(!s->menu || !s->keys || state!=WL_KEYBOARD_KEY_STATE_PRESSED)return;
    xkb_keysym_t sym=xkb_state_key_get_one_sym(s->keys,key+8);
    s->keycode=0;
    if(sym==XKB_KEY_Escape){s->pending|=CLOSED;return;}
    if(sym==XKB_KEY_Return || sym==XKB_KEY_KP_Enter)s->keycode=1;
    else if(sym==XKB_KEY_Up)s->keycode=2;
    else if(sym==XKB_KEY_Down)s->keycode=3;
    else if(sym==XKB_KEY_BackSpace){size_t n=strlen(s->query);if(n){char*prev=g_utf8_find_prev_char(s->query,s->query+n);if(prev)*prev=0;}s->selected=0;}
    else {size_t n=strlen(s->query);char utf[16];int len=xkb_state_key_get_utf8(s->keys,key+8,utf,sizeof utf);
      if(len>0 && len<(int)sizeof utf && n+(size_t)len<sizeof s->query && !g_unichar_iscntrl(g_utf8_get_char(utf)) && !xkb_state_mod_name_is_active(s->keys,XKB_MOD_NAME_CTRL,XKB_STATE_MODS_EFFECTIVE)){memcpy(s->query+n,utf,len+1);s->selected=0;}}
    s->pending|=KEY|REDRAW;
}
static void mods(void*d,struct wl_keyboard*k,uint32_t serial,uint32_t dep,uint32_t lat,uint32_t lock,uint32_t group){(void)k;(void)serial;struct host*s=d;if(s->keys)xkb_state_update_mask(s->keys,dep,lat,lock,0,0,group);}
static const struct wl_keyboard_listener keyboard_listener={.keymap=keymap,.enter=key_enter,.leave=key_leave,.key=key_event,.modifiers=mods};
static void seat_caps(void *d, struct wl_seat *seat, uint32_t caps) {
    struct host *s = d;
    if(s->menu && (caps&WL_SEAT_CAPABILITY_KEYBOARD) && !s->keyboard){s->keyboard=wl_seat_get_keyboard(seat);if(s->keyboard)wl_keyboard_add_listener(s->keyboard,&keyboard_listener,s);}
    if(!(caps&WL_SEAT_CAPABILITY_KEYBOARD) && s->keyboard){wl_keyboard_destroy(s->keyboard);s->keyboard=NULL;}
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !s->pointer) {
        s->pointer = wl_seat_get_pointer(seat);
        if (s->pointer) wl_pointer_add_listener(s->pointer, &pointer_listener, s);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && s->pointer) {
        wl_pointer_destroy(s->pointer); s->pointer = NULL; s->inside = false;
    }
}
static const struct wl_seat_listener seat_listener = { .capabilities = seat_caps };
static void shm_format(void *d, struct wl_shm *shm, uint32_t format) { (void)d; (void)shm; (void)format; }
static const struct wl_shm_listener shm_listener = { .format = shm_format };
static void global(void *d, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t version) {
    struct host *s = d;
    if (!strcmp(iface, wl_compositor_interface.name) && !s->compositor && version >= 3) {
        s->compositor = wl_registry_bind(reg, name, &wl_compositor_interface, version < 4 ? version : 4);
    } else if (!strcmp(iface, wl_shm_interface.name) && !s->shm) {
        s->shm = wl_registry_bind(reg, name, &wl_shm_interface, 1);
        if (s->shm) wl_shm_add_listener(s->shm, &shm_listener, s);
    } else if (!strcmp(iface, zwlr_layer_shell_v1_interface.name) && !s->layer_shell) {
        s->layer_shell = wl_registry_bind(reg, name, &zwlr_layer_shell_v1_interface, 1);
    } else if (!strcmp(iface, wl_seat_interface.name) && !s->seat) {
        s->seat = wl_registry_bind(reg, name, &wl_seat_interface, 1);
        s->seat_name = name;
        if (s->seat) wl_seat_add_listener(s->seat, &seat_listener, s);
    } else if (!strcmp(iface, wl_output_interface.name)) {
        for (int i = 0; i < OUTPUT_COUNT; ++i) if (!s->outputs[i].wl) {
            struct output *o = &s->outputs[i];
            o->owner = s; o->name = name; o->scale = 1;
            o->wl = wl_registry_bind(reg, name, &wl_output_interface, version < 2 ? version : 2);
            if (o->wl) wl_output_add_listener(o->wl, &output_listener, o);
            break;
        }
    }
}
static void global_remove(void *d, struct wl_registry *reg, uint32_t name) {
    (void)reg;
    struct host *s = d;
    for (int i = 0; i < OUTPUT_COUNT; ++i) if (s->outputs[i].wl && s->outputs[i].name == name) {
        wl_output_destroy(s->outputs[i].wl);
        memset(&s->outputs[i], 0, sizeof(s->outputs[i]));
        recompute_scale(s);
    }
    if (s->seat && s->seat_name == name) {
        if(s->keyboard) {wl_keyboard_destroy(s->keyboard);s->keyboard=NULL;}
        if (s->pointer) wl_pointer_destroy(s->pointer);
        wl_seat_destroy(s->seat);
        s->pointer = NULL; s->seat = NULL; s->inside = false;
    }
}
static const struct wl_registry_listener registry_listener = { .global = global, .global_remove = global_remove };
static void release(void *d, struct wl_buffer *wl) {
    (void)wl;
    struct buffer *b = d;
    b->busy = false;
    if (b->owner->waiting) { b->owner->waiting = false; b->owner->pending |= REDRAW; }
}
static const struct wl_buffer_listener buffer_listener = { .release = release };
static void free_buffer(struct buffer *b) {
    if (b->image) cairo_surface_destroy(b->image);
    if (b->wl) wl_buffer_destroy(b->wl);
    if (b->pixels) munmap(b->pixels, b->bytes);
    memset(b, 0, sizeof(*b));
}
static bool new_buffer(struct host *s, struct buffer *b, int w, int h) {
    const int stride = cairo_format_stride_for_width(CAIRO_FORMAT_RGB24, w);
    if (stride <= 0 || h <= 0 || (uint64_t)stride * (uint64_t)h > 64u * 1024u * 1024u) return false;
    const size_t bytes = (size_t)stride * (size_t)h;
    int fd = memfd_create("sangui-panel", MFD_CLOEXEC);
    if (fd < 0) return false;
    if (ftruncate(fd, (off_t)bytes) != 0) { close(fd); return false; }
    void *pixels = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (pixels == MAP_FAILED) { close(fd); return false; }
    struct wl_buffer *wl = NULL;
    if (s->display) {
        struct wl_shm_pool *pool = wl_shm_create_pool(s->shm, fd, (int)bytes);
        if (!pool) { close(fd); munmap(pixels, bytes); return false; }
        wl = wl_shm_pool_create_buffer(pool, 0, w, h, stride, WL_SHM_FORMAT_XRGB8888);
        wl_shm_pool_destroy(pool);
        if (!wl) { close(fd); munmap(pixels, bytes); return false; }
    }
    close(fd);
    cairo_surface_t *image = cairo_image_surface_create_for_data(pixels, CAIRO_FORMAT_RGB24, w, h, stride);
    if (cairo_surface_status(image) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(image); if (wl) wl_buffer_destroy(wl); munmap(pixels, bytes); return false;
    }
    *b = (struct buffer){ .owner = s, .wl = wl, .image = image, .pixels = pixels, .bytes = bytes, .w = w, .h = h, .stride = stride };
    if (wl) wl_buffer_add_listener(wl, &buffer_listener, b);
    return true;
}
static void destroy(struct host *s) {
    if (!s) return;
    if (s->cr) cairo_destroy(s->cr);
    if(s->keyboard) wl_keyboard_destroy(s->keyboard);
    if(s->keys) xkb_state_unref(s->keys);
    if(s->keymap) xkb_keymap_unref(s->keymap);
    if(s->xkb) xkb_context_unref(s->xkb);
    g_list_free_full(s->apps,g_object_unref);
    for (int i = 0; i < BUFFER_COUNT; ++i) free_buffer(&s->buffers[i]);
    if (s->pointer) wl_pointer_destroy(s->pointer);
    if (s->seat) wl_seat_destroy(s->seat);
    for (int i = 0; i < OUTPUT_COUNT; ++i) if (s->outputs[i].wl) wl_output_destroy(s->outputs[i].wl);
    if (s->layer) zwlr_layer_surface_v1_destroy(s->layer);
    if (s->surface) wl_surface_destroy(s->surface);
    if (s->layer_shell) wl_proxy_destroy((struct wl_proxy *)s->layer_shell); /* manager bound at v1 */
    if (s->shm) wl_shm_destroy(s->shm);
    if (s->compositor) wl_compositor_destroy(s->compositor);
    if (s->registry) wl_registry_destroy(s->registry);
    if (s->display) wl_display_disconnect(s->display);
    free(s);
}
static uint64_t open_layer(int32_t height, int mode) {
    bool menu=mode!=0;
    if (height <= 0 || height > 1024) return 0;
    struct host *s = calloc(1, sizeof(*s));
    if (!s) return 0;
    s->scale = 1; s->bar_height = height; s->menu=menu; s->mode=mode;
    s->display = wl_display_connect(NULL);
    if (!s->display) { destroy(s); return 0; }
    s->registry = wl_display_get_registry(s->display);
    if (!s->registry || wl_registry_add_listener(s->registry, &registry_listener, s) != 0 || wl_display_roundtrip(s->display) < 0 || !s->compositor || !s->shm || !s->layer_shell) { destroy(s); return 0; }
    s->surface = wl_compositor_create_surface(s->compositor);
    if (!s->surface) { destroy(s); return 0; }
    wl_surface_add_listener(s->surface, &surface_listener, s);
    s->layer = zwlr_layer_shell_v1_get_layer_surface(s->layer_shell, s->surface, NULL, ZWLR_LAYER_SHELL_V1_LAYER_TOP, "sangui");
    if (!s->layer) { destroy(s); return 0; }
    zwlr_layer_surface_v1_add_listener(s->layer, &layer_listener, s);
    zwlr_layer_surface_v1_set_size(s->layer, menu?440:0, (uint32_t)height);
    zwlr_layer_surface_v1_set_anchor(s->layer, ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM | (menu?0:(ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT|ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT)));
    zwlr_layer_surface_v1_set_exclusive_zone(s->layer, menu?0:height);
    if(menu) zwlr_layer_surface_v1_set_margin(s->layer,0,0,6,0);
    zwlr_layer_surface_v1_set_keyboard_interactivity(s->layer, menu?ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE:ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
    wl_surface_commit(s->surface); /* initial commit must have no buffer */
    return (uint64_t)(uintptr_t)s;
}
uint64_t sangui_shm_open(int32_t height){return open_layer(height,false);}
uint64_t sangui_shm_menu(int32_t height,int32_t mode){return open_layer(height,mode);}
void sangui_shm_close(uint64_t h) { destroy(host(h)); }
int32_t sangui_shm_poll(uint64_t h, int32_t timeout) {
    struct host *s = host(h);
    if (wl_display_dispatch_pending(s->display) < 0) return CLOSED;
    if(!s->menu && ipc_events()) s->pending |= REDRAW;
    if (!s->pending) {
        struct pollfd fd = { .fd = wl_display_get_fd(s->display), .events = POLLIN };
        if (wl_display_flush(s->display) < 0) {
            if (errno != EAGAIN) return CLOSED;
            fd.events |= POLLOUT;
        }
        int ready = poll(&fd, 1, timeout);
        if (ready < 0 && errno != EINTR) return CLOSED;
        if (ready > 0) {
            if (fd.revents & (POLLERR | POLLHUP | POLLNVAL)) return CLOSED;
            if ((fd.revents & POLLIN) && wl_display_dispatch(s->display) < 0) return CLOSED;
            if ((fd.revents & POLLOUT) && wl_display_flush(s->display) < 0 && errno != EAGAIN) return CLOSED;
        }
    }
    unsigned pending = s->pending;
    s->pending = 0;
    return (int32_t)pending;
}
int32_t sangui_shm_width(uint64_t h) { return host(h)->width; }
int32_t sangui_shm_height(uint64_t h) { return host(h)->height; }
int32_t sangui_shm_click_x(uint64_t h) { return host(h)->click_x; }
int32_t sangui_shm_click_y(uint64_t h) { return host(h)->click_y; }
int32_t sangui_shm_begin(uint64_t h) {
    struct host *s = host(h);
    if (!s->configured) return 0;
    if (s->cr) return -1;
    int w = s->width * s->scale, height = s->height * s->scale;
    struct buffer *b = NULL;
    for (int i = 0; i < BUFFER_COUNT; ++i) if (!s->buffers[i].busy) {
        b = &s->buffers[i];
        if (b->w == w && b->h == height && b->image) break;
    }
    if (!b) { s->waiting = true; return 0; }
    if (b->w != w || b->h != height || !b->image) {
        free_buffer(b);
        if (!new_buffer(s, b, w, height)) return -1;
    }
    s->drawing = b;
    s->cr = cairo_create(b->image);
    if (cairo_status(s->cr) != CAIRO_STATUS_SUCCESS) { cairo_destroy(s->cr); s->cr = NULL; s->drawing = NULL; return -1; }
    cairo_scale(s->cr, s->scale, s->scale);
    return 1;
}
static void color(cairo_t *cr, uint32_t rgb) { cairo_set_source_rgb(cr, ((rgb >> 16) & 255) / 255.0, ((rgb >> 8) & 255) / 255.0, (rgb & 255) / 255.0); }
void sangui_shm_fill(uint64_t h, uint32_t rgb) { cairo_t *cr = host(h)->cr; color(cr, rgb); cairo_paint(cr); }
void sangui_shm_rect(uint64_t h, int32_t x, int32_t y, int32_t w, int32_t height, uint32_t rgb) {
    cairo_t *cr = host(h)->cr;
    color(cr, rgb); cairo_rectangle(cr, x, y, w, height); cairo_fill(cr);
}
static bool text_setup(cairo_t *cr, const uint8_t *text, uint64_t len, int size, int bold, char out[256]) {
    if (len >= 256 || memchr(text, '\0', (size_t)len)) return false;
    memcpy(out, text, (size_t)len); out[len] = '\0';
    cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    return true;
}
int32_t sangui_shm_text_width(uint64_t h, const uint8_t *text, uint64_t len, int32_t size, int32_t bold) {
    cairo_t *cr = host(h)->cr;
    char buf[256]; cairo_text_extents_t ext;
    if (!text_setup(cr, text, len, size, bold, buf)) return 0;
    cairo_text_extents(cr, buf, &ext);
    return (int32_t)(ext.x_advance + 0.999);
}
void sangui_shm_text(uint64_t h, const uint8_t *text, uint64_t len, int32_t x, int32_t y, int32_t height, int32_t size, int32_t bold, uint32_t rgb) {
    cairo_t *cr = host(h)->cr;
    char buf[256]; cairo_font_extents_t ext;
    if (!text_setup(cr, text, len, size, bold, buf)) return;
    cairo_font_extents(cr, &ext);
    color(cr, rgb); cairo_move_to(cr, x, y + (height - ext.ascent - ext.descent) / 2.0 + ext.ascent);
    cairo_show_text(cr, buf);
}
int32_t sangui_shm_present(uint64_t h) {
    struct host *s = host(h);
    if (!s->cr || !s->drawing) return -1;
    cairo_status_t status = cairo_status(s->cr);
    cairo_destroy(s->cr); s->cr = NULL;
    struct buffer *b = s->drawing; s->drawing = NULL;
    cairo_surface_flush(b->image);
    if (status != CAIRO_STATUS_SUCCESS || cairo_surface_status(b->image) != CAIRO_STATUS_SUCCESS) return -1;
    if (!s->display) return 0; /* preview uses the same buffer and draw code */
    wl_surface_set_buffer_scale(s->surface, s->scale);
    wl_surface_attach(s->surface, b->wl, 0, 0);
    if (wl_proxy_get_version((struct wl_proxy *)s->surface) >= 4) wl_surface_damage_buffer(s->surface, 0, 0, b->w, b->h);
    else wl_surface_damage(s->surface, 0, 0, s->width, s->height);
    wl_surface_commit(s->surface);
    b->busy = true;
    if (wl_display_flush(s->display) < 0 && errno != EAGAIN) return -1;
    return 0;
}

/* Offscreen preview uses the same Cairo/memfd buffer and Blood layout, without
 * connecting to any compositor. It also makes the renderer measurable in CI. */
uint64_t sangui_shm_preview(int32_t w, int32_t height) {
    if (w <= 0 || w > 16384 || height <= 0 || height > 1024) return 0;
    struct host *s = calloc(1, sizeof(*s));
    if (!s) return 0;
    s->width = w; s->height = height; s->scale = 1; s->configured = true;
    return (uint64_t)(uintptr_t)s;
}
int32_t sangui_shm_save(uint64_t h, const uint8_t *path, uint64_t len) {
    struct host *s = host(h);
    if (s->display || s->cr || len == 0 || len >= 4096 || memchr(path, '\0', (size_t)len)) return -1;
    char name[4096]; memcpy(name, path, (size_t)len); name[len] = '\0';
    for (int i = 0; i < BUFFER_COUNT; ++i) if (s->buffers[i].image) {
        return cairo_surface_write_to_png(s->buffers[i].image, name) == CAIRO_STATUS_SUCCESS ? 0 : -1;
    }
    return -1;
}

static gint app_compare(gconstpointer a,gconstpointer b){return g_utf8_collate(g_app_info_get_display_name((GAppInfo*)a),g_app_info_get_display_name((GAppInfo*)b));}
static void app_filter(struct host*s){
    if(!s->apps)s->apps=g_list_sort(g_app_info_get_all(),app_compare);
    s->result_count=0;char*q=g_utf8_casefold(s->query,-1);
    /* Physical-key fallback for common Russian QWERTY layout. */
    const char*ru="йцукенгшщзхъфывапролджэячсмитьбюё";
    const char*en="qwertyuiop[]asdfghjkl;'zxcvbnm,.`";
    GString*alt=g_string_new(NULL);
    for(const char*p=q;*p;p=g_utf8_next_char(p)){
        gunichar c=g_utf8_get_char(p);const char*r=g_utf8_strchr(ru,-1,c);
        if(r)g_string_append_c(alt,en[g_utf8_pointer_to_offset(ru,r)]);
        else if(c<128)g_string_append_c(alt,(char)c);
        else g_string_append_unichar(alt,c);
    }
    for(GList*l=s->apps;l && s->result_count<9;l=l->next){
        GAppInfo*a=l->data;if(!g_app_info_should_show(a))continue;
        char*n=g_utf8_casefold(g_app_info_get_display_name(a),-1);
        const char*id=g_app_info_get_id(a);char*i=g_utf8_casefold(id?id:"",-1);
        if(strstr(n,q)||strstr(i,q)||strstr(n,alt->str)||strstr(i,alt->str))s->results[s->result_count++]=a;
        g_free(n);g_free(i);
    }
    g_free(q);g_string_free(alt,TRUE);if(s->selected>=s->result_count)s->selected=s->result_count? s->result_count-1:0;
}
static void label(uint64_t h,const char*t,int x,int y,int height,int size,int bold,uint32_t color){
    if(!t || !g_utf8_validate(t,-1,NULL))return;
    sangui_shm_text(h,(const uint8_t*)t,strlen(t),x,y,height,size,bold,color);
}
void sangui_shm_apps(uint64_t h){
    struct host*s=host(h);
    if(s->mode==2 && s->query[0]=='>'){
        label(h,s->query,28,64,42,16,0,0xf4eef3);
        label(h,"COMMAND · Enter to run",26,134,34,14,1,0xed627a);
        label(h,"Arguments and quoting supported; no shell expansion",26,168,34,12,0,0xb7a8b7);
        return;
    }
    app_filter(s);
    cairo_save(s->cr);cairo_rectangle(s->cr,26,64,388,42);cairo_clip(s->cr);
    label(h,s->query[0]?s->query:"Search applications",28,64,42,16,0,s->query[0]?0xf4eef3:0x9b8e9e);cairo_restore(s->cr);
    for(int i=0;i<s->result_count;i++){int y=134+i*36;
      if(i==s->selected)sangui_shm_rect(h,16,y,408,34,0x29272b);
      sangui_shm_rect(h,26,y+9,16,16,0xb26b72);
      cairo_save(s->cr);cairo_rectangle(s->cr,54,y,358,34);cairo_clip(s->cr);
      label(h,g_app_info_get_display_name(s->results[i]),54,y,34,14,0,0xf4eef3);cairo_restore(s->cr);
    }
    if(!s->result_count)label(h,"No applications found",26,134,34,14,0,0xb7a8b7);
}
int32_t sangui_shm_menu_event(uint64_t h,int32_t event){
    if(!(event&(KEY|CLICK)))return 0;struct host*s=host(h);
    if(s->mode==2 && s->query[0]=='>'){
        if(!((event&KEY)&&s->keycode==1))return 0;
        GError*err=NULL;gchar**argv=NULL;gint argc=0;bool ok=false;
        if(g_shell_parse_argv(s->query+1,&argc,&argv,&err)&&argc>0)
          ok=g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH,NULL,NULL,NULL,&err);
        g_strfreev(argv);if(err){fprintf(stderr,"sangui: %s\n",err->message);g_error_free(err);}return ok?1:0;
    }
    app_filter(s);int pick=-1;
    if(event&KEY){if(s->keycode==1)pick=s->selected;else if(s->keycode==2 && s->selected>0)s->selected--;else if(s->keycode==3 && s->selected+1<s->result_count)s->selected++;}
    if((event&CLICK)&&s->click_x>=16&&s->click_x<424&&s->click_y>=134)pick=(s->click_y-134)/36;
    if(pick>=0 && pick<s->result_count){
        GError*err=NULL;GAppLaunchContext*ctx=g_app_launch_context_new();
        bool ok=g_app_info_launch(s->results[pick],NULL,ctx,&err);g_object_unref(ctx);
        if(err){fprintf(stderr,"sangui: %s\n",err->message);g_error_free(err);}
        return ok?1:0;
    }return 0;
}

int32_t sangui_shm_ipc_open(void){return ipc_open();}
void sangui_shm_ipc_close(void){ipc_close();}
int32_t sangui_shm_workspace_count(void){return ipc_count();}
int32_t sangui_shm_workspace_focus(int32_t i){return ipc_focus(i);}
void sangui_shm_workspace(uint64_t h,int32_t i,int32_t x,int32_t y,int32_t width,int32_t height){
    sangui_shm_rect(h,x,y,width,height,ipc_active(i)?0xe4d8da:0x242126);
    const char*t=ipc_label(i);int tw=sangui_shm_text_width(h,(const uint8_t*)t,strlen(t),13,1);
    label(h,t,x+(width-tw)/2,y,height,13,1,ipc_active(i)?0x211c24:0xf4eef3);
}
void sangui_shm_layout(uint64_t h,int32_t x,int32_t y,int32_t width,int32_t height){
    struct host*s=host(h);cairo_save(s->cr);cairo_rectangle(s->cr,x,y,width,height);cairo_clip(s->cr);
    label(h,ipc_layout(),x,y,height,13,0,0xcac0ce);cairo_restore(s->cr);
}

void sangui_shm_ipc_preview(void){ipc_preview();}
void sangui_shm_title(uint64_t h,int32_t x,int32_t y,int32_t width,int32_t height){
    if(width<=0)return;struct host*s=host(h);cairo_save(s->cr);cairo_rectangle(s->cr,x,y,width,height);cairo_clip(s->cr);
    label(h,ipc_title(),x,y,height,13,0,0xcac0ce);cairo_restore(s->cr);
}
void sangui_shm_query(uint64_t h,const uint8_t*q,uint64_t n){
    struct host*s=host(h);if(n<sizeof s->query&&g_utf8_validate((const char*)q,(gssize)n,NULL)){memcpy(s->query,q,n);s->query[n]=0;}
}

void sangui_shm_wait(uint64_t main_handle,uint64_t menu_handle,int32_t timeout){
    struct host*a=host(main_handle),*b=host(menu_handle);
    struct host*hosts[]={a,b};struct pollfd fds[4];int n=0;
    for(int i=0;i<2;i++){
      struct host*s=hosts[i];if(!s)continue;
      if(wl_display_dispatch_pending(s->display)<0){s->pending|=CLOSED;return;}
      if(s->pending)return;
      short events=POLLIN;if(wl_display_flush(s->display)<0){if(errno!=EAGAIN){s->pending|=CLOSED;return;}events|=POLLOUT;}
      fds[n++]=(struct pollfd){.fd=wl_display_get_fd(s->display),.events=events};
    }
    int fd=ipc_fd();if(fd>=0)fds[n++]=(struct pollfd){.fd=fd,.events=POLLIN};
    fd=ctl_fd();if(fd>=0)fds[n++]=(struct pollfd){.fd=fd,.events=POLLIN};
    if(poll(fds,n,timeout)<0&&errno!=EINTR)a->pending|=CLOSED;
}

int32_t sangui_shm_ctl_open(void){return ctl_open();}
void sangui_shm_ctl_close(void){ctl_close();}
int32_t sangui_shm_ctl_next(void){return ctl_next();}
int32_t sangui_shm_ctl_send(const uint8_t*c,uint64_t n){char b[32];if(n>=sizeof b||memchr(c,0,n))return -1;memcpy(b,c,n);b[n]=0;return ctl_send(b);}
void sangui_shm_mode(uint64_t h,int32_t mode){host(h)->mode=mode;}
