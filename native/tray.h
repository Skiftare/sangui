#ifndef SANGUI_TRAY_H
#define SANGUI_TRAY_H
#include <cairo/cairo.h>
int tray_open(void);
void tray_close(void);
int tray_events(void);
int tray_count(void);
void tray_draw(cairo_t*,int,int,int,int);
int tray_activate(int,int,int,int);
int tray_menu_count(void);
const char *tray_menu_label(int i);
int tray_menu_enabled(int i);
int tray_menu_submenu(int i);
int tray_menu_select(int i);
int tray_menu_back(void);
void tray_menu_close(void);
#endif
