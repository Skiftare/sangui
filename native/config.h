#ifndef SANGUI_CONFIG_H
#define SANGUI_CONFIG_H
#include <glib.h>
#include <stdint.h>
enum { M_WORKSPACES=1,M_START,M_TASKS,M_WM_LAYOUT,M_LANGUAGE,M_CLOCK,M_SETTINGS,M_TRAY,M_SPACER,M_SCREENSHOT,M_RUNNER,M_PLUGIN=100 };
enum { C_BG,C_PANEL,C_CARD,C_ACCENT,C_TEXT,C_MUTED,C_LINE,C_HOVER,C_SELECTED,C_ON_ACCENT };
void cfg_load(void);
void cfg_close(void);
int cfg_save(void);
int cfg_nmodules(void);
int cfg_module(int index);
int cfg_zone(int module);
int cfg_set_zone(int module,int zone);
int cfg_dock_zone(void);
void cfg_cycle_dock_zone(void);
int cfg_padding(void);
int cfg_gap(void);
const char *cfg_module_name(int id);
int cfg_toggle(int id);
int cfg_move(int id,int delta);
int cfg_move_to(int id,int pos);
uint32_t cfg_theme_swatch(int index,int role);
uint32_t cfg_color(int type);
const char *cfg_theme(void);
const char *cfg_icon_theme(void);
int cfg_theme_count(void);
const char *cfg_theme_at(int i);
int cfg_set_theme(int i);
int cfg_lang_mode(void);
int cfg_labels(void);
int cfg_motion(void);
void cfg_toggle_labels(void);
void cfg_toggle_motion(void);
void cfg_cycle_lang(void);
void cfg_set_lang(int mode);
const char *cfg_background(void);
int cfg_bg_count(void);
const char *cfg_bg_at(int i);
void cfg_next_bg(void);
const char *cfg_plugin_label(int id);
const char *cfg_plugin_command(int id);
int cfg_plugin_count(void);
char **cfg_pins(void);
int cfg_toggle_pin(const char*id);
int cfg_order_pins(const char*const*ids,int n);
int cfg_is_pin(const char*id);
int cfg_valid_desktop_id(const char*id);
char *cfg_shortcut_field(const char*id,int field);
int cfg_shortcut_set(const char*id,int field,const char*value);
int cfg_shortcut_hidden(const char*id);
int cfg_shortcut_hide(const char*id,int hidden);
int cfg_remove_from_folder(const char*folder,const char*id);
int cfg_tray_hidden(const char*id);
int cfg_tray_rank(const char*id,int hidden);
int cfg_tray_order(const char*const*ids,int n,int hidden,const char*moved);
char **cfg_folders(void);
char **cfg_folder_apps(const char*name);
#endif
