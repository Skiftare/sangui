#ifndef SANGUI_TRAY_H
#define SANGUI_TRAY_H
#include <cairo/cairo.h>
int tray_open(void);
void tray_close(void);
int tray_events(void);
int tray_count(void);
int tray_group_count(int hidden);
int tray_move(int from_hidden,int from,int to_hidden,int to);
const char*tray_group_name(int hidden,int index);
void tray_draw_group(cairo_t*,int,int,int,int,int);
int tray_activate_group(int,int,int,int,int);
void tray_draw(cairo_t*,int,int,int,int);
int tray_activate(int,int,int,int);
int tray_menu_count(void);
const char *tray_menu_label(int i);
int tray_menu_enabled(int i);
int tray_menu_submenu(int i);
int tray_menu_toggle(int i);
int tray_menu_separator(int i);
int tray_menu_select(int i);
int tray_menu_back(void);
void tray_menu_close(void);
void tray_menu_preview(void);
void tray_overflow_preview(void);
#endif
