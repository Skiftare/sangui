#ifndef SANGUI_UI_H
#define SANGUI_UI_H
#include <cairo/cairo.h>
#include <stdint.h>
void ui_font(cairo_t*,int,int,int);
void ui_fill(cairo_t*,double,double,double,double,double,uint32_t);
void ui_outline(cairo_t*,double,double,double,double,double,double,uint32_t);
void ui_text(cairo_t*,const char*,double,double,double,int,int,uint32_t);
void ui_mono(cairo_t*,const char*,double,double,double,int,int,uint32_t);
double ui_width(cairo_t*,const char*,int,int);
void ui_text_fit(cairo_t*,const char*,double,double,double,double,int,int,uint32_t);
void ui_center(cairo_t*,const char*,double,double,double,double,int,int,uint32_t);
void ui_two_lines(cairo_t*,const char*,int,int,int,int,int,uint32_t);
void ui_mark(cairo_t*,int,int,int,uint32_t);
void ui_search(cairo_t*,int,int,uint32_t);
void ui_sliders(cairo_t*,int,int,uint32_t);
#endif
