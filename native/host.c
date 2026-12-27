#define _GNU_SOURCE
#include <cairo/cairo.h>
#include <wayland-client.h>
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/* The protocol and pixel operations live here; Blood owns the panel model,
 * layout, colors, button hit-testing, clock and event loop. No GPU runtime. */
enum { CLOSED = 1, REDRAW = 2, CLICK = 4, BUFFER_COUNT = 2, OUTPUT_COUNT = 16 };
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
static void seat_caps(void *d, struct wl_seat *seat, uint32_t caps) {
    struct host *s = d;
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
uint64_t sangui_shm_open(int32_t height) {
    if (height <= 0 || height > 1024) return 0;
    struct host *s = calloc(1, sizeof(*s));
    if (!s) return 0;
    s->scale = 1; s->bar_height = height;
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
    zwlr_layer_surface_v1_set_size(s->layer, 0, (uint32_t)height);
    zwlr_layer_surface_v1_set_anchor(s->layer, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
    zwlr_layer_surface_v1_set_exclusive_zone(s->layer, height);
    zwlr_layer_surface_v1_set_keyboard_interactivity(s->layer, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
    wl_surface_commit(s->surface); /* initial commit must have no buffer */
    return (uint64_t)(uintptr_t)s;
}
void sangui_shm_close(uint64_t h) { destroy(host(h)); }
int32_t sangui_shm_poll(uint64_t h, int32_t timeout) {
    struct host *s = host(h);
    if (wl_display_dispatch_pending(s->display) < 0) return CLOSED;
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
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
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
