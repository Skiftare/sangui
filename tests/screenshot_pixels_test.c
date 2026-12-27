/*
 * Synthetic frozen desktop fixture. Build from the repository root:
 * cc -O2 -ffunction-sections -fdata-sections -c native/host.c \
 *    $(pkg-config --cflags cairo wayland-client wayland-cursor gio-2.0 gio-unix-2.0 gdk-pixbuf-2.0 xkbcommon json-c) -o /tmp/shot-host.o
 * cc -O2 -Wl,--gc-sections tests/screenshot_pixels_test.c /tmp/shot-host.o \
 *    $(pkg-config --cflags --libs cairo) -lm -o /tmp/shot-pixels && /tmp/shot-pixels
 *
 * Calls the actual native editor crop ABI; no Wayland, grim, clipboard,
 * real screen captures, user configuration or personal files are involved.
 */
#include <assert.h>
#include <cairo/cairo.h>
#include <stdint.h>
#include <stdio.h>

extern uint64_t sangui_shm_editor_crop(uint64_t,int32_t,int32_t,int32_t,int32_t);
extern void sangui_shm_editor_free(uint64_t);

static uint32_t pixel(int x,int y) {
    return 0xff000000u | ((uint32_t)(x & 255)<<16) |
        ((uint32_t)(y & 255)<<8) | (uint32_t)((x ^ y) & 255);
}

int main(void) {
    /* Logical outputs (-1920,0) 1920×1080 at 1× and (0,0) 2560×1440
       captured into a uniform 2× frozen composite. The selection crosses
       the seam at x=3840. No reduced display preview is ever a crop source. */
    const int pw=8960,ph=2880,x=3640,y=48,w=600,h=200;
    cairo_surface_t *frozen=cairo_image_surface_create(CAIRO_FORMAT_RGB24,pw,ph);
    assert(cairo_surface_status(frozen)==CAIRO_STATUS_SUCCESS);
    cairo_surface_flush(frozen);
    unsigned char *data=cairo_image_surface_get_data(frozen);
    int stride=cairo_image_surface_get_stride(frozen);
    for(int row=0;row<ph;row++) {
        uint32_t *p=(uint32_t *)(data+row*stride);
        for(int col=0;col<pw;col++) p[col]=pixel(col,row);
    }
    cairo_surface_mark_dirty(frozen);
    uint64_t source=(uintptr_t) frozen;
    uint64_t result=sangui_shm_editor_crop(source,x,y,w,h);
    assert(result);
    cairo_surface_t *crop=(cairo_surface_t *)(uintptr_t)result;
    assert(cairo_image_surface_get_width(crop)==w);
    assert(cairo_image_surface_get_height(crop)==h);
    cairo_surface_flush(crop);
    data=cairo_image_surface_get_data(crop);
    stride=cairo_image_surface_get_stride(crop);
    for(int row=0;row<h;row++) {
        uint32_t *p=(uint32_t *)(data+row*stride);
        for(int col=0;col<w;col++) assert((p[col]&0xffffff)==(pixel(x+col,y+row)&0xffffff));
    }
    assert(!sangui_shm_editor_crop(source,-1,0,1,1));
    assert(!sangui_shm_editor_crop(source,0,0,0,1));
    assert(!sangui_shm_editor_crop(source,pw-1,ph-1,2,2));
    sangui_shm_editor_free(result);
    cairo_surface_destroy(frozen);
    puts("PASS: cross-output 600×200 crop retains all 120,000 original pixels; invalid edges rejected");
}
