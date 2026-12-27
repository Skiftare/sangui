#ifndef SANGUI_SCREENSHOT_H
#define SANGUI_SCREENSHOT_H
#include <stdbool.h>
#include <cairo/cairo.h>
int screenshot_capture(int mode,char**path);
int screenshot_export(cairo_surface_t*,bool copy);
int screenshot_run(int mode,bool copy);
int screenshot_spawn(int mode,bool copy);
int screenshot_spawn_frozen(int mode);
#endif
