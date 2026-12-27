#ifndef SANGUI_CONFIG_H
#define SANGUI_CONFIG_H
#include <glib.h>
#include <stdint.h>
enum { M_WORKSPACES=1,M_START,M_TASKS,M_WM_LAYOUT,M_LANGUAGE,M_CLOCK,M_SETTINGS,M_TRAY,M_SPACER,M_SCREENSHOT,M_PLUGIN=100 };
enum { C_BG,C_PANEL,C_CARD,C_ACCENT,C_TEXT,C_MUTED,C_LINE };
void cfg_load(void);
void cfg_close(void);
int cfg_save(void);
int cfg_nmodules(void);
int cfg_module(int index);
const char *cfg_module_name(int id);
int cfg_toggle(int id);
int cfg_move(int id,int delta);
uint32_t cfg_color(int type);
const char *cfg_theme(void);
const char *cfg_icon_theme(void);
int cfg_theme_count(void);
const char *cfg_theme_at(int i);
int cfg_set_theme(int i);
int cfg_lang_mode(void);
void cfg_cycle_lang(void);
const char *cfg_background(void);
int cfg_bg_count(void);
const char *cfg_bg_at(int i);
void cfg_next_bg(void);
const char *cfg_plugin_label(int id);
const char *cfg_plugin_command(int id);
int cfg_plugin_count(void);
char **cfg_pins(void);
int cfg_toggle_pin(const char*id);
char **cfg_folders(void);
char **cfg_folder_apps(const char*name);
#endif
