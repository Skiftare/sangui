#define _GNU_SOURCE
#include "config.h"
#include <glib/gstdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
static GKeyFile *key;
static char *root,*file,*theme_dir,*bg_dir;
static GPtrArray *themes,*backgrounds;
static int modules[32], nm, language;
static char *theme,*icons,*background;
static uint32_t colors[7];
static const char*names[]={NULL,"workspaces","start","tasks","wm-layout","language","clock","settings","tray","spacer","screenshot"};
static const char*color_names[]={"background","panel","card","accent","text","muted","line"};
static const uint32_t palettes[][7]={
 {0x151218,0x121014,0x302832,0xed627a,0xf6e9ef,0xb7a8b7,0x403842},
 {0x131a23,0x0e141b,0x233440,0x85d4be,0xe5f0f6,0x9cadbd,0x364856},
 {0xf3efe7,0xe7e0d3,0xded5c6,0xa34b36,0x2a2520,0x635b51,0xc0b5a5}
};
static const char*builtin[]={"Sangui","Tundra","Paper"};
static struct {char*id,*label,*command;} plugins[16];static int np;
static bool safe_name(const char*s){return s&&*s&&strlen(s)<64&&strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")==strlen(s);}
static void free_strings(void){
 g_clear_pointer(&theme,g_free);g_clear_pointer(&icons,g_free);g_clear_pointer(&background,g_free);
 if(themes)g_ptr_array_free(themes,TRUE);themes=NULL;if(backgrounds)g_ptr_array_free(backgrounds,TRUE);backgrounds=NULL;
 for(int i=0;i<np;i++){g_free(plugins[i].id);g_free(plugins[i].label);g_free(plugins[i].command);}np=0;
}
static void collect(const char*dir,GPtrArray*a,const char*ext){
 GDir*d=g_dir_open(dir,0,NULL);if(!d)return;const char*n;
 while(a->len<64&&(n=g_dir_read_name(d))){
   if(!g_str_has_suffix(n,ext))continue;char*base=g_strndup(n,strlen(n)-strlen(ext));
   if(safe_name(base)){bool dup=false;for(guint i=0;i<a->len;i++)if(!strcmp(base,g_ptr_array_index(a,i)))dup=true;if(!dup)g_ptr_array_add(a,base);else g_free(base);}
   else g_free(base);
 }g_dir_close(d);
}
static uint32_t parse_color(const char*s,uint32_t fallback){if(!s||strlen(s)!=7||s[0]!='#'||strspn(s+1,"0123456789abcdefABCDEF")!=6)return fallback;return (uint32_t)strtoul(s+1,NULL,16);}
static void theme_load(void){
 memcpy(colors,palettes[0],sizeof colors);
 for(int i=0;i<3;i++)if(!strcmp(theme,builtin[i])){memcpy(colors,palettes[i],sizeof colors);return;}
 if(!safe_name(theme))return;
 char*p=g_strdup_printf("%s/%s.ini",theme_dir,theme);GKeyFile*k=g_key_file_new();
 if(g_key_file_load_from_file(k,p,G_KEY_FILE_NONE,NULL))for(int i=0;i<7;i++){char*v=g_key_file_get_string(k,"colors",color_names[i],NULL);colors[i]=parse_color(v,colors[i]);g_free(v);}
 g_key_file_unref(k);g_free(p);
}
static void plugins_load(void){
 char*pdir=g_build_filename(root,"plugins",NULL);GDir*d=g_dir_open(pdir,0,NULL);
 if(d){const char*n;while(np<16&&(n=g_dir_read_name(d))){
   if(!g_str_has_suffix(n,".ini"))continue;char*base=g_strndup(n,strlen(n)-4);
   if(!safe_name(base)){g_free(base);continue;}char*p=g_build_filename(pdir,n,NULL);GKeyFile*k=g_key_file_new();
   if(g_key_file_load_from_file(k,p,G_KEY_FILE_NONE,NULL)&&g_key_file_get_integer(k,"plugin","api",NULL)==1){
     char*l=g_key_file_get_string(k,"plugin","label",NULL);
     if(l&&g_utf8_validate(l,-1,NULL)&&strlen(l)<100){plugins[np].id=base;plugins[np].label=l;plugins[np].command=g_key_file_get_string(k,"plugin","command",NULL);np++;base=NULL;}else g_free(l);
   }g_key_file_unref(k);g_free(p);g_free(base);
 }g_dir_close(d);}g_free(pdir);
}
static int id_for(const char*n){for(int i=1;i<=M_SCREENSHOT;i++)if(!strcmp(n,names[i]))return i;for(int i=0;i<np;i++)if(!strcmp(n,plugins[i].id))return M_PLUGIN+i;return 0;}
void cfg_load(void){
 if(!root){root=g_build_filename(g_get_user_config_dir(),"sangui",NULL);file=g_build_filename(root,"config.ini",NULL);theme_dir=g_build_filename(root,"themes",NULL);bg_dir=g_build_filename(root,"backgrounds",NULL);}
 if(key)g_key_file_unref(key);key=g_key_file_new();free_strings();
 g_key_file_load_from_file(key,file,G_KEY_FILE_KEEP_COMMENTS,NULL);
 theme=g_key_file_get_string(key,"appearance","theme",NULL);if(!safe_name(theme)){g_free(theme);theme=g_strdup("Sangui");}
 icons=g_key_file_get_string(key,"appearance","icons",NULL);if(!safe_name(icons)){g_free(icons);icons=g_strdup("hicolor");}
 background=g_key_file_get_string(key,"appearance","background",NULL);if(!background)background=g_strdup("");
 language=g_key_file_get_integer(key,"panel","language",NULL);if(language<0||language>2)language=0;
 themes=g_ptr_array_new_with_free_func(g_free);for(int i=0;i<3;i++)g_ptr_array_add(themes,g_strdup(builtin[i]));collect(theme_dir,themes,".ini");
 backgrounds=g_ptr_array_new_with_free_func(g_free);g_ptr_array_add(backgrounds,g_strdup(""));
 GDir*d=g_dir_open(bg_dir,0,NULL);if(d){const char*n;while(backgrounds->len<64&&(n=g_dir_read_name(d)))if(g_str_has_suffix(n,".png")||g_str_has_suffix(n,".jpg")||g_str_has_suffix(n,".jpeg")||g_str_has_suffix(n,".webp"))g_ptr_array_add(backgrounds,g_build_filename(bg_dir,n,NULL));g_dir_close(d);}
 plugins_load();nm=0;gsize len=0;char**list=g_key_file_get_string_list(key,"panel","modules",&len,NULL);
 if(list){for(gsize i=0;i<len&&nm<32;i++){int id=id_for(list[i]);bool dup=false;for(int j=0;j<nm;j++)if(modules[j]==id)dup=true;if(id&&!dup)modules[nm++]=id;}g_strfreev(list);}
 else {int def[]={M_WORKSPACES,M_SPACER,M_START,M_TASKS,M_WM_LAYOUT,M_LANGUAGE,M_TRAY,M_CLOCK,M_SCREENSHOT,M_SETTINGS};nm=sizeof def/sizeof def[0];memcpy(modules,def,sizeof def);}
 theme_load();
}
void cfg_close(void){if(key)g_key_file_unref(key);key=NULL;free_strings();g_clear_pointer(&root,g_free);g_clear_pointer(&file,g_free);g_clear_pointer(&theme_dir,g_free);g_clear_pointer(&bg_dir,g_free);}
int cfg_save(void){
 if(!key||g_mkdir_with_parents(root,0700)<0)return -1;
 const char*list[32];for(int i=0;i<nm;i++)list[i]=cfg_module_name(modules[i]);
 g_key_file_set_string_list(key,"panel","modules",list,nm);
 g_key_file_set_integer(key,"panel","language",language);g_key_file_set_string(key,"appearance","theme",theme);g_key_file_set_string(key,"appearance","icons",icons);g_key_file_set_string(key,"appearance","background",background);
 gsize len=0;char*data=g_key_file_to_data(key,&len,NULL);bool ok=g_file_set_contents(file,data,(gssize)len,NULL);g_free(data);return ok?0:-1;
}
int cfg_nmodules(void){return nm;}
int cfg_module(int i){return i>=0&&i<nm?modules[i]:0;}
const char*cfg_module_name(int id){if(id>0&&id<=M_SCREENSHOT)return names[id];if(id>=M_PLUGIN&&id<M_PLUGIN+np)return plugins[id-M_PLUGIN].id;return "";}
int cfg_toggle(int id){if(!*cfg_module_name(id))return -1;for(int i=0;i<nm;i++)if(modules[i]==id){memmove(modules+i,modules+i+1,(nm-i-1)*sizeof modules[0]);nm--;return cfg_save();}if(nm<32){modules[nm++]=id;return cfg_save();}return -1;}
int cfg_move(int id,int delta){for(int i=0;i<nm;i++)if(modules[i]==id){int j=i+delta;if(j<0||j>=nm)return 0;int t=modules[i];modules[i]=modules[j];modules[j]=t;return cfg_save();}return -1;}
uint32_t cfg_color(int t){return t>=0&&t<7?colors[t]:0;}
const char*cfg_theme(void){return theme?theme:"Sangui";}
const char*cfg_icon_theme(void){return icons?icons:"hicolor";}
int cfg_theme_count(void){return themes?(int)themes->len:0;}
const char*cfg_theme_at(int i){return themes&&i>=0&&(guint)i<themes->len?g_ptr_array_index(themes,i):"";}
int cfg_set_theme(int i){if(!*cfg_theme_at(i))return -1;g_free(theme);theme=g_strdup(cfg_theme_at(i));theme_load();return cfg_save();}
int cfg_lang_mode(void){return language;}
void cfg_cycle_lang(void){language=(language+1)%3;cfg_save();}
const char*cfg_background(void){return background?background:"";}
int cfg_bg_count(void){return backgrounds?(int)backgrounds->len:0;}
const char*cfg_bg_at(int i){return backgrounds&&i>=0&&(guint)i<backgrounds->len?g_ptr_array_index(backgrounds,i):"";}
void cfg_next_bg(void){int i=0;while(i<cfg_bg_count()&&strcmp(background,cfg_bg_at(i)))i++;i=(i+1)%cfg_bg_count();g_free(background);background=g_strdup(cfg_bg_at(i));cfg_save();}
const char*cfg_plugin_label(int id){return id>=M_PLUGIN&&id<M_PLUGIN+np?plugins[id-M_PLUGIN].label:"";}
const char*cfg_plugin_command(int id){return id>=M_PLUGIN&&id<M_PLUGIN+np?plugins[id-M_PLUGIN].command:NULL;}
int cfg_plugin_count(void){return np;}
char**cfg_pins(void){return g_key_file_get_string_list(key,"start","pins",NULL,NULL);}
char**cfg_folders(void){return g_key_file_get_keys(key,"folders",NULL,NULL);}
char**cfg_folder_apps(const char*n){return g_key_file_get_string_list(key,"folders",n,NULL,NULL);}

int cfg_toggle_pin(const char*id){
 if(!id||!*id||strlen(id)>256)return -1;
 char**pins=cfg_pins();GPtrArray*a=g_ptr_array_new_with_free_func(g_free);bool found=false;
 if(pins)for(int i=0;pins[i];i++){if(!strcmp(pins[i],id))found=true;else g_ptr_array_add(a,g_strdup(pins[i]));}
 if(!found)g_ptr_array_add(a,g_strdup(id));g_strfreev(pins);
 g_key_file_set_string_list(key,"start","pins",(const char*const*)a->pdata,a->len);g_ptr_array_free(a,TRUE);return cfg_save();
}
