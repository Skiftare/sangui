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
#include "config.h"
#include "icons.h"
#include "tray.h"
#include "screenshot.h"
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
    GAppInfo *results[512];
    char *folders[32];
    int folder_count;
    char folder[128];
    int offset;
    int module_x[32],module_w[32],module_id[32],module_count;
    int settings_tab,settings_scroll;
    bool screenshot_copy;
    int result_count, selected;
    uint32_t seat_name;
    struct output outputs[OUTPUT_COUNT];
    struct buffer buffers[BUFFER_COUNT];
    struct buffer *drawing;
    cairo_t *cr;
    int width, height, scale, bar_height;
    int px, py, click_x, click_y, click_button;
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
    if (s->inside && (button>=0x110&&button<=0x112) && state == WL_POINTER_BUTTON_STATE_RELEASED) {
        s->click_x = s->px; s->click_y = s->py; s->click_button=button; s->pending |= CLICK;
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
    if(s->mode==3&&(sym==XKB_KEY_Page_Up||sym==XKB_KEY_Page_Down)){
      int max=(s->settings_tab==0?10+cfg_plugin_count():cfg_theme_count())-11;if(max<0)max=0;
      s->settings_scroll+=sym==XKB_KEY_Page_Up?-11:11;if(s->settings_scroll<0)s->settings_scroll=0;if(s->settings_scroll>max)s->settings_scroll=max;s->pending|=REDRAW;return;
    }
    if(sym==XKB_KEY_Escape){if(s->mode==4&&!tray_menu_back()){s->selected=0;s->pending|=REDRAW;return;}if(s->folder[0]){s->folder[0]=0;s->selected=0;s->pending|=REDRAW;return;}s->pending|=CLOSED;return;}
    if(sym==XKB_KEY_Return || sym==XKB_KEY_KP_Enter)s->keycode=1;
    else if(sym==XKB_KEY_Up)s->keycode=2;
    else if(sym==XKB_KEY_Down)s->keycode=3;
    else if(sym==XKB_KEY_Left)s->keycode=4;
    else if(sym==XKB_KEY_Right)s->keycode=5;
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
    for(int i=0;i<s->folder_count;i++)g_free(s->folders[i]);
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
    zwlr_layer_surface_v1_set_size(s->layer, menu?(mode==1?620:mode==3?600:mode==4||mode==5?360:440):0, (uint32_t)height);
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
    if(!s->menu && (ipc_events()|tray_events())) s->pending |= REDRAW;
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
    for(int i=0;i<s->folder_count;i++)g_free(s->folders[i]);s->folder_count=0;
    s->result_count=0;
    if(s->mode==1&&!s->query[0]&&!s->folder[0]){char**fs=cfg_folders();if(fs){for(int i=0;fs[i]&&s->folder_count<32;i++)if(strlen(fs[i])<sizeof s->folder)s->folders[s->folder_count++]=g_strdup(fs[i]);g_strfreev(fs);}}
    char**pins=s->mode==1?(s->folder[0]?cfg_folder_apps(s->folder):cfg_pins()):NULL;
    char*q=g_utf8_casefold(s->query,-1);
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
    if(!s->query[0]&&pins)for(int i=0;pins[i]&&s->result_count<512;i++)for(GList*l=s->apps;l;l=l->next){GAppInfo*a=l->data;const char*id=g_app_info_get_id(a);if(id&&!strcmp(id,pins[i])&&g_app_info_should_show(a)){s->results[s->result_count++]=a;break;}}
    if(!s->folder[0]||s->query[0])for(GList*l=s->apps;l && s->result_count<512;l=l->next){
        GAppInfo*a=l->data;if(!g_app_info_should_show(a))continue;
        char*n=g_utf8_casefold(g_app_info_get_display_name(a),-1);
        const char*id=g_app_info_get_id(a);char*i=g_utf8_casefold(id?id:"",-1);
        bool dup=false;for(int z=0;z<s->result_count;z++)if(s->results[z]==a)dup=true;
        if(!dup&&(strstr(n,q)||strstr(i,q)||strstr(n,alt->str)||strstr(i,alt->str)))s->results[s->result_count++]=a;
        g_free(n);g_free(i);
    }
    g_free(q);g_string_free(alt,TRUE);g_strfreev(pins);
    int total=s->result_count+s->folder_count;if(s->selected>=total)s->selected=total?total-1:0;
    int page=s->mode==1?16:9;s->offset=(s->selected/page)*page;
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
    cairo_save(s->cr);cairo_rectangle(s->cr,26,64,s->width-52,42);cairo_clip(s->cr);
    label(h,s->query[0]?s->query:"Search applications",28,64,42,16,0,s->query[0]?0xf4eef3:0x9b8e9e);cairo_restore(s->cr);
    if(s->mode==1){
      int total=s->folder_count+s->result_count;
      if(s->folder[0])label(h,s->folder,20,110,22,12,1,cfg_color(C_ACCENT));
      for(int j=0;j<16&&s->offset+j<total;j++){
        int i=s->offset+j,x=16+(j%4)*147,y=146+(j/4)*104;
        if(i==s->selected){sangui_shm_rect(h,x,y,140,96,cfg_color(C_CARD));sangui_shm_rect(h,x,y,2,96,cfg_color(C_ACCENT));}
        const char*n;GIcon*icon=NULL;
        if(i<s->folder_count){n=s->folders[i];icon=g_themed_icon_new("folder");}
        else {GAppInfo*a=s->results[i-s->folder_count];n=g_app_info_get_display_name(a);icon=g_app_info_get_icon(a);}
        if(!icon_draw(s->cr,icon,x+50,y+9,40)){
            sangui_shm_rect(h,x+52,y+11,36,36,cfg_color(C_LINE));
            if(n&&*n){char*first=g_utf8_substring(n,0,1);label(h,first,x+63,y+11,36,18,1,cfg_color(C_TEXT));g_free(first);}
        }if(i<s->folder_count&&icon)g_object_unref(icon);
        cairo_save(s->cr);cairo_rectangle(s->cr,x+5,y+54,130,38);cairo_clip(s->cr);
        char*shown=NULL;
        if(n&&g_utf8_validate(n,-1,NULL)&&g_utf8_strlen(n,-1)>16){char*prefix=g_utf8_substring(n,0,15);shown=g_strconcat(prefix,"…",NULL);g_free(prefix);}
        label(h,shown?shown:n,x+8,y+54,34,12,0,cfg_color(C_TEXT));g_free(shown);cairo_restore(s->cr);
      }
      char page[64];snprintf(page,sizeof page,"%d–%d / %d",total?s->offset+1:0,total<s->offset+16?total:s->offset+16,total);label(h,page,20,574,22,12,0,cfg_color(C_MUTED));
    }else{
      for(int j=0;j<9&&s->offset+j<s->result_count;j++){int i=s->offset+j,y=134+j*36;
        if(i==s->selected)sangui_shm_rect(h,16,y,408,34,cfg_color(C_CARD));
        if(!icon_draw(s->cr,g_app_info_get_icon(s->results[i]),26,y+5,24))sangui_shm_rect(h,26,y+9,16,16,cfg_color(C_ACCENT));
        cairo_save(s->cr);cairo_rectangle(s->cr,54,y,358,34);cairo_clip(s->cr);
        label(h,g_app_info_get_display_name(s->results[i]),54,y,34,14,0,cfg_color(C_TEXT));cairo_restore(s->cr);
      }
    }
    if(!s->result_count&&!s->folder_count)label(h,"No applications found",26,134,34,14,0,cfg_color(C_MUTED));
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
    int total=s->result_count+s->folder_count,step=s->mode==1?4:1;
    if(event&KEY){if(s->keycode==1)pick=s->selected;else if(s->keycode==2&&s->selected>=step)s->selected-=step;else if(s->keycode==3&&s->selected+step<total)s->selected+=step;else if(s->keycode==4&&s->selected>0)s->selected--;else if(s->keycode==5&&s->selected+1<total)s->selected++;}

    if((event&CLICK)&&(s->click_button==0x110||s->click_button==0x111)){
      if(s->mode==1&&s->click_x>=16&&s->click_x<604&&s->click_y>=146&&s->click_y<562)pick=s->offset+(s->click_y-146)/104*4+(s->click_x-16)/147;
      else if(s->mode!=1&&s->click_x>=16&&s->click_x<424&&s->click_y>=134&&s->click_y<458)pick=s->offset+(s->click_y-134)/36;
    }
    if((event&CLICK)&&s->click_button==0x111){
      if(s->mode==1&&pick>=s->folder_count&&pick<s->folder_count+s->result_count){cfg_toggle_pin(g_app_info_get_id(s->results[pick-s->folder_count]));s->pending|=REDRAW;}
      return 0;
    }
    if(pick>=0&&pick<s->folder_count){snprintf(s->folder,sizeof s->folder,"%s",s->folders[pick]);s->query[0]=0;s->selected=0;s->pending|=REDRAW;return 0;}
    pick-=s->folder_count;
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

void sangui_shm_cfg_open(void){cfg_load();}
void sangui_shm_cfg_close(void){icons_clear();cfg_close();}
void sangui_shm_cfg_reload(void){icons_clear();cfg_load();}
uint32_t sangui_shm_color(int32_t role){return cfg_color(role);}
void sangui_shm_background(uint64_t h){struct host*s=host(h);image_background(s->cr,cfg_background(),s->width,s->height);}

static int mod_width(int id){
 switch(id){
 case M_WORKSPACES:return ipc_count()?6+36*ipc_count():36;
 case M_START:return 84;
 case M_TASKS:case M_SPACER:return -1;
 case M_WM_LAYOUT:return 40;
 case M_LANGUAGE:return cfg_lang_mode()==0?142:52;
 case M_CLOCK:return 68;
 case M_SETTINGS:case M_SCREENSHOT:return 40;
 case M_TRAY:return tray_count()*30+4;
 default:return id>=M_PLUGIN?96:0;
 }
}
int32_t sangui_shm_modules(void){return cfg_nmodules();}
int32_t sangui_shm_module_kind(int32_t i){return cfg_module(i);}
int32_t sangui_shm_module_width(int32_t i){return mod_width(cfg_module(i));}
void sangui_shm_module(uint64_t h,int32_t i,int32_t x,int32_t w){
 struct host*s=host(h);if(i<0||i>=32||w<=0)return;int id=cfg_module(i);
 s->module_id[i]=id;s->module_x[i]=x;s->module_w[i]=w;if(i>=s->module_count)s->module_count=i+1;
 cairo_save(s->cr);cairo_rectangle(s->cr,x,0,w,s->height);cairo_clip(s->cr);
 int H=s->height;uint32_t fg=cfg_color(C_TEXT),accent=cfg_color(C_ACCENT),card=cfg_color(C_CARD);
 if(id==M_WORKSPACES){
   if(!ipc_count())label(h,"—",x+13,0,H,13,0,cfg_color(C_MUTED));
   for(int a=0;a<ipc_count()&&a*36+34<=w;a++){
     int xx=x+4+a*36;sangui_shm_rect(h,xx,5,32,H-10,ipc_active(a)?accent:card);
     label(h,ipc_label(a),xx+8,5,H-10,13,1,ipc_active(a)?cfg_color(C_BG):fg);
   }
 }else if(id==M_START){
   sangui_shm_rect(h,x+4,4,w-8,H-8,card);
   for(int a=0;a<2;a++)for(int b=0;b<2;b++)sangui_shm_rect(h,x+13+a*8,11+b*8,6,6,accent);
   label(h,"START",x+32,0,H,12,1,fg);
 }else if(id==M_TASKS){
   int n=ipc_task_count();int tw=n? w/n:0;if(tw>156)tw=156;if(tw<36)tw=36;
   for(int a=0;a<n&&a*tw+tw<=w;a++){
     int xx=x+a*tw;
     if(ipc_task_active(a)){sangui_shm_rect(h,xx+2,3,tw-4,H-6,card);sangui_shm_rect(h,xx+6,H-3,tw-12,2,accent);}
     if(!icon_class(s->cr,ipc_task_class(a),xx+8,6,24))label(h,"□",xx+10,0,H,18,0,fg);
     if(tw>=70){cairo_save(s->cr);cairo_rectangle(s->cr,xx+36,0,tw-40,H);cairo_clip(s->cr);label(h,*ipc_task_title(a)?ipc_task_title(a):ipc_task_class(a),xx+36,0,H,12,0,fg);cairo_restore(s->cr);}
   }
   if(!n&&w>90)label(h,ipc_title(),x+8,0,H,12,0,cfg_color(C_MUTED));
 }else if(id==M_WM_LAYOUT){
   const char*l=ipc_wm_layout();
   if(!*l)label(h,"—",x+12,0,H,14,0,cfg_color(C_MUTED));
   else if(strstr(l,"scroll")){for(int j=0;j<3;j++)sangui_shm_rect(h,x+8+j*9,8,7,20,j==1?accent:cfg_color(C_LINE));}
   else {sangui_shm_rect(h,x+8,8,12,20,accent);sangui_shm_rect(h,x+22,8,10,9,fg);sangui_shm_rect(h,x+22,19,10,9,fg);}
 }else if(id==M_LANGUAGE){
   const char*l=ipc_layout();int mode=cfg_lang_mode();
   if(mode==0)label(h,l,x+6,0,H,12,0,fg);
   else {
     const char*shortname=NULL,*flag=NULL;
     if(g_str_has_prefix(l,"English")){shortname="EN";if(strstr(l,"US"))flag="US";else if(strstr(l,"UK"))flag="GB";}
     else if(g_str_has_prefix(l,"Russian")){shortname="RU";flag="RU";}
     else if(g_str_has_prefix(l,"German")){shortname="DE";flag="DE";}
     else if(g_str_has_prefix(l,"French")){shortname="FR";flag="FR";}
     else if(g_str_has_prefix(l,"Spanish"))shortname="ES";
     else if(g_str_has_prefix(l,"Ukrainian")){shortname="UK";flag="UA";}
     char fallback[4]="—";if(!shortname&&g_ascii_isalpha(l[0])&&g_ascii_isalpha(l[1])){fallback[0]=g_ascii_toupper(l[0]);fallback[1]=g_ascii_toupper(l[1]);fallback[2]=0;}if(!shortname)shortname=fallback;
     if(mode==2&&flag){
        int xx=x+10,yy=10;
        if(!strcmp(flag,"RU")||!strcmp(flag,"DE")){uint32_t a=!strcmp(flag,"RU")?0xffffff:0x111111,b=!strcmp(flag,"RU")?0x2858a3:0xc63438,c=!strcmp(flag,"RU")?0xbe3441:0xefc34e;sangui_shm_rect(h,xx,yy,27,6,a);sangui_shm_rect(h,xx,yy+6,27,6,b);sangui_shm_rect(h,xx,yy+12,27,6,c);}
        else if(!strcmp(flag,"UA")){sangui_shm_rect(h,xx,yy,27,9,0x366ac1);sangui_shm_rect(h,xx,yy+9,27,9,0xefce49);}
        else if(!strcmp(flag,"FR")){sangui_shm_rect(h,xx,yy,9,18,0x3455a1);sangui_shm_rect(h,xx+9,yy,9,18,0xffffff);sangui_shm_rect(h,xx+18,yy,9,18,0xb63343);}
        else if(!strcmp(flag,"US")){
            for(int j=0;j<13;j++){int y0=yy+j*18/13,y1=yy+(j+1)*18/13;sangui_shm_rect(h,xx,y0,27,y1-y0,j%2?0xffffff:0xb63343);}
            sangui_shm_rect(h,xx,yy,12,10,0x354871);
            for(int a=0;a<3;a++)for(int b=0;b<4;b++)sangui_shm_rect(h,xx+2+b*3,yy+1+a*3,1,1,0xffffff);
        }else if(!strcmp(flag,"GB")){
            sangui_shm_rect(h,xx,yy,27,18,0x344c89);
            cairo_save(s->cr);cairo_rectangle(s->cr,xx,yy,27,18);cairo_clip(s->cr);
            cairo_set_source_rgb(s->cr,1,1,1);cairo_set_line_width(s->cr,4);cairo_move_to(s->cr,xx,yy);cairo_line_to(s->cr,xx+27,yy+18);cairo_move_to(s->cr,xx+27,yy);cairo_line_to(s->cr,xx,yy+18);cairo_stroke(s->cr);cairo_restore(s->cr);
            sangui_shm_rect(h,xx+10,yy,7,18,0xffffff);sangui_shm_rect(h,xx,yy+6,27,6,0xffffff);sangui_shm_rect(h,xx+12,yy,3,18,0xb63343);sangui_shm_rect(h,xx,yy+8,27,2,0xb63343);
        }else {label(h,flag,x+12,0,H,13,1,fg);}
     }else label(h,shortname,x+12,0,H,13,1,fg);
   }
 }else if(id==M_SETTINGS){label(h,"≡",x+12,0,H,20,1,accent);}
 else if(id==M_SCREENSHOT){color(s->cr,accent);cairo_rectangle(s->cr,x+10,10,20,16);cairo_stroke(s->cr);cairo_arc(s->cr,x+20,18,5,0,6.283185307);cairo_stroke(s->cr);sangui_shm_rect(h,x+15,7,10,3,accent);}
 else if(id==M_TRAY){for(int a=0;a<tray_count()&&(a+1)*30<=w;a++)tray_draw(s->cr,a,x+a*30+4,6,24);}
 else if(id>=M_PLUGIN){label(h,cfg_plugin_label(id),x+6,0,H,12,0,fg);}
 cairo_restore(s->cr);
}
void sangui_shm_module_reset(uint64_t h){host(h)->module_count=0;}
static bool spawn_command(const char*cmd){
 if(!cmd||!*cmd)return false;GError*err=NULL;gchar**argv=NULL;gint argc=0;bool ok=false;
 if(g_shell_parse_argv(cmd,&argc,&argv,&err)&&argc>0)ok=g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH,NULL,NULL,NULL,&err);
 g_strfreev(argv);if(err){fprintf(stderr,"sangui: %s\n",err->message);g_error_free(err);}return ok;
}
int32_t sangui_shm_panel_click(uint64_t h){
 struct host*s=host(h);int x=s->click_x;
 for(int i=0;i<s->module_count;i++)if(x>=s->module_x[i]&&x<s->module_x[i]+s->module_w[i]){
   int id=s->module_id[i],dx=x-s->module_x[i],w=s->module_w[i];
   if(id==M_TRAY){return tray_activate(dx/30,s->click_button,s->click_x,s->click_y)?4:0;}
   if(s->click_button!=0x110)return 0;
   if(id==M_START)return 1;if(id==M_SETTINGS)return 3;if(id==M_SCREENSHOT)return 5;
   if(id==M_WORKSPACES&&dx>=4){int j=(dx-4)/36;if(j<ipc_count())ipc_focus(j);}
   if(id==M_TASKS&&ipc_task_count()){int tw=w/ipc_task_count();if(tw>156)tw=156;if(tw<36)tw=36;int j=dx/tw;if((j+1)*tw<=w)ipc_task_focus(j);}
   if(id==M_LANGUAGE){cfg_cycle_lang();s->pending|=REDRAW;}
   if(id>=M_PLUGIN)spawn_command(cfg_plugin_command(id));
   return 0;
 }
 return 0;
}
static int settings_id_at(int row){return row<10?row+1:M_PLUGIN+row-10;}
void sangui_shm_settings(uint64_t h){
 struct host*s=host(h);uint32_t fg=cfg_color(C_TEXT),accent=cfg_color(C_ACCENT),card=cfg_color(C_CARD),muted=cfg_color(C_MUTED);
 label(h,"PANEL CONSTRUCTOR",20,18,32,20,1,fg);
 const char*tabs[]={"Modules","Themes","Background"};
 for(int i=0;i<3;i++){int x=20+i*180;sangui_shm_rect(h,x,58,170,34,s->settings_tab==i?card:cfg_color(C_PANEL));label(h,tabs[i],x+12,58,34,14,1,s->settings_tab==i?accent:fg);}
 if(s->settings_tab==0){
   int total=10+cfg_plugin_count();
   for(int row=0;row<11&&row+s->settings_scroll<total;row++){
     int id=settings_id_at(row+s->settings_scroll),y=112+row*40,pos=-1;
     for(int j=0;j<cfg_nmodules();j++)if(cfg_module(j)==id)pos=j;
     sangui_shm_rect(h,20,y,560,36,card);char b[32];snprintf(b,sizeof b,"%s",pos>=0?"ON":"OFF");label(h,b,30,y,36,12,1,pos>=0?accent:muted);
     label(h,cfg_module_name(id),90,y,36,14,0,fg);
     if(pos>=0){char idx[20];snprintf(idx,sizeof idx,"#%d",pos+1);label(h,idx,360,y,36,13,0,muted);label(h,"←",460,y,36,18,1,fg);label(h,"→",520,y,36,18,1,fg);}
   }label(h,"Click ON/OFF · arrows reorder · PgUp/PgDn scroll",20,566,24,12,0,muted);
 }else if(s->settings_tab==1){
   for(int j=0;j<11&&j+s->settings_scroll<cfg_theme_count();j++){int i=j+s->settings_scroll,y=112+j*40;sangui_shm_rect(h,20,y,560,36,card);label(h,cfg_theme_at(i),36,y,36,14,1,!strcmp(cfg_theme(),cfg_theme_at(i))?accent:fg);}
   label(h,"Themes are local INI palettes. Click to apply.",20,566,24,12,0,muted);
 }else {
   label(h,"Menu background (local images)",20,110,30,15,1,fg);
   const char*b=cfg_background();char*name=g_path_get_basename(*b?b:"None");label(h,name,20,146,34,14,0,muted);g_free(name);
   sangui_shm_rect(h,20,192,560,40,card);label(h,"Next background →",38,192,40,14,1,accent);
   label(h,"Language format:",20,260,32,14,1,fg);
   sangui_shm_rect(h,20,300,560,40,card);const char*m[]={"Full name","Two letters","Layout flag (where known)"};label(h,m[cfg_lang_mode()],38,300,40,14,0,fg);
 }
}
int32_t sangui_shm_settings_event(uint64_t h,int32_t event){
 struct host*s=host(h);if(!(event&CLICK)||s->click_button!=0x110)return 0;
 int x=s->click_x,y=s->click_y;if(y>=58&&y<92&&x>=20&&x<560){s->settings_tab=(x-20)/180;s->settings_scroll=0;return 1;}
 if(s->settings_tab==0&&y>=112&&y<552){
   int row=(y-112)/40+s->settings_scroll;if(row>=10+cfg_plugin_count())return 0;int id=settings_id_at(row);
   if(x<85)cfg_toggle(id);else if(x>=440&&x<510)cfg_move(id,-1);else if(x>=510)cfg_move(id,1);else return 0;return 1;
 }
 if(s->settings_tab==1&&y>=112&&y<552){int i=(y-112)/40+s->settings_scroll;if(i<cfg_theme_count()){cfg_set_theme(i);icons_clear();return 1;}}
 if(s->settings_tab==2){if(y>=192&&y<232){cfg_next_bg();return 1;}if(y>=300&&y<340){cfg_cycle_lang();return 1;}}
 return 0;
}

void sangui_shm_tray_open(void){tray_open();}
void sangui_shm_tray_close(void){tray_close();}

void sangui_shm_tray_menu(uint64_t h){
 struct host*s=host(h);label(h,"TRAY / MENU",18,12,32,18,1,cfg_color(C_TEXT));
 int count=tray_menu_count(),offset=(s->selected/11)*11;
 for(int row=0;row<11&&offset+row<count;row++){
   int i=row+offset,y=52+row*32;if(i==s->selected)sangui_shm_rect(h,10,y,340,30,cfg_color(C_CARD));
   cairo_save(s->cr);cairo_rectangle(s->cr,20,y,300,30);cairo_clip(s->cr);label(h,tray_menu_label(i),20,y,30,13,0,tray_menu_enabled(i)?cfg_color(C_TEXT):cfg_color(C_MUTED));cairo_restore(s->cr);
   if(tray_menu_submenu(i))label(h,"›",328,y,30,18,1,cfg_color(C_ACCENT));
 }label(h,"Esc Back / Close     Enter Select",18,410,24,12,0,cfg_color(C_MUTED));
}
int32_t sangui_shm_tray_menu_event(uint64_t h,int32_t event){
 struct host*s=host(h);int n=tray_menu_count(),pick=-1;
 if(event&KEY){if(s->keycode==1)pick=s->selected;else if(s->keycode==2&&s->selected>0)s->selected--;else if(s->keycode==3&&s->selected+1<n)s->selected++;}
 if((event&CLICK)&&s->click_button==0x110&&s->click_y>=52&&s->click_y<404)pick=(s->selected/11)*11+(s->click_y-52)/32;
 if(pick>=0&&pick<n){int r=tray_menu_select(pick);s->selected=0;return r;}return 0;
}
void sangui_shm_tray_menu_close(void){tray_menu_close();}

int32_t sangui_shm_screenshot(int32_t mode,int32_t copy){return screenshot_run(mode,copy!=0);}
void sangui_shm_screenshot_menu(uint64_t h){
 struct host*s=host(h);uint32_t fg=cfg_color(C_TEXT),card=cfg_color(C_CARD),accent=cfg_color(C_ACCENT);
 label(h,"SCREENSHOT",18,12,42,20,1,fg);
 sangui_shm_rect(h,16,64,328,42,card);label(h,"Select region",26,64,42,15,1,fg);
 sangui_shm_rect(h,16,112,328,42,card);label(h,"Entire screen(s)",26,112,42,15,1,fg);
 sangui_shm_rect(h,16,160,328,34,card);label(h,s->screenshot_copy?"[x] Copy PNG to clipboard":"[ ] Copy PNG to clipboard",26,160,34,13,0,accent);
 label(h,"Saved in Pictures/Screenshots · Esc close",18,204,24,11,0,cfg_color(C_MUTED));
}
int32_t sangui_shm_screenshot_event(uint64_t h,int32_t event){
 struct host*s=host(h);if(!(event&CLICK)||s->click_button!=0x110||s->click_x<16||s->click_x>=344)return 0;
 if(s->click_y>=160&&s->click_y<194){s->screenshot_copy=!s->screenshot_copy;return 0;}
 int mode=s->click_y>=64&&s->click_y<106?1:s->click_y>=112&&s->click_y<154?2:0;
 return mode&&screenshot_spawn(mode,s->screenshot_copy)==0?1:0;
}
