#ifndef SANGUI_WINDOW_PREVIEW_H
#define SANGUI_WINDOW_PREVIEW_H
#include <cairo/cairo.h>
int window_preview_start(const char *address);
int window_preview_ready(void);
int window_preview_busy(void);
int window_preview_fd(void);
cairo_surface_t *window_preview_take(void);
void window_preview_cancel(void);
void window_preview_shutdown(void);
#endif
