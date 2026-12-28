#define _GNU_SOURCE
#include "../native/config.h"
#include <assert.h>
#include <glib/gstdio.h>
#include <string.h>

static void list_is(char**actual,const char*const*expected){
 assert(actual);for(gsize i=0;;i++){assert((actual[i]==NULL)==(expected[i]==NULL));if(!expected[i])break;assert(!strcmp(actual[i],expected[i]));}g_strfreev(actual);
}
static void key_list(GKeyFile*k,const char*path,const char*group,const char*name,const char*const*expected){assert(g_key_file_load_from_file(k,path,G_KEY_FILE_NONE,NULL));list_is(g_key_file_get_string_list(k,group,name,NULL,NULL),expected);}
int main(void){
 char *root=g_dir_make_tmp("sangui-config-lists-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,TRUE);
 char *dir=g_build_filename(root,"sangui",NULL),*path=g_build_filename(dir,"config.ini",NULL),*legacy=g_build_filename(dir,"start-home.ini",NULL);assert(g_mkdir(dir,0700)==0);
 GKeyFile*k=g_key_file_new();const char*const pins[]={"bad","one.desktop","two.desktop","one.desktop",""};g_key_file_set_string_list(k,"start","pins",pins,5);
 const char*const visible[]={"a","old","old",""},*const hidden[]={"moved","hidden"},*const forced[]={"moved","force","force"};g_key_file_set_string_list(k,"tray","visible",visible,4);g_key_file_set_string_list(k,"tray","hidden",hidden,2);g_key_file_set_string_list(k,"tray","forced-visible",forced,3);
 char big[4][65];for(int i=0;i<4;i++){memset(big[i],'a'+i,64);big[i][64]=0;}
 const char*const aliases[]={"bad,alias"," ",big[0],big[1],big[2],big[3],"x","X"};g_key_file_set_string_list(k,"shortcut:a.desktop","aliases",aliases,8);
 g_key_file_set_integer(k,"lockscreen","dim",100);g_key_file_set_integer(k,"lockscreen","blur",15);g_key_file_set_integer(k,"lockscreen","duration",155);g_key_file_set_string(k,"effects","preset","gLaSs");g_key_file_set_integer(k,"effects","runner",64);g_key_file_set_string(k,"runner","position","UNKNOWN");g_key_file_set_boolean(k,"runner","bottom",TRUE);
 assert(g_key_file_save_to_file(k,path,NULL));assert(g_file_set_contents(legacy,"sections=places,apps\nsections=apps, places\n",-1,NULL));cfg_load();
 assert(cfg_lock_setting(4)==90&&cfg_lock_setting(5)==15&&cfg_lock_setting(7)==155&&!cfg_lock_setting(8));
 cfg_lock_cycle(4);cfg_lock_cycle(5);cfg_lock_cycle(7);assert(cfg_lock_setting(4)==58&&cfg_lock_setting(5)==16&&cfg_lock_setting(7)==160);
 assert(g_key_file_load_from_file(k,path,G_KEY_FILE_NONE,NULL)&&g_key_file_get_integer(k,"lockscreen","blur",NULL)==19&&g_key_file_get_integer(k,"lockscreen","duration",NULL)==165);
 assert(cfg_set_lock_setting(5,-3)==0&&cfg_lock_setting(5)==0&&cfg_set_lock_setting(8,1)==-1);
 assert(cfg_effect_preset()==0&&cfg_surface_opacity(2)==96&&cfg_surface_opacity(7)==100&&cfg_surface_opacity(9)==100);assert(cfg_set_effect_preset(1)==0&&cfg_surface_opacity(2)==100);
 assert(cfg_runner_position()==RUNNER_BOTTOM&&cfg_set_runner_position(RUNNER_TOP)==0&&cfg_runner_position()==RUNNER_TOP);
 assert(cfg_toggle_pin("one.desktop")==0);list_is(cfg_pins(),(const char*const[]){"bad","two.desktop","",NULL});assert(cfg_toggle_pin("three.desktop")==0);
 const char*const order[]={"three.desktop","missing.desktop","two.desktop","three.desktop"};assert(cfg_order_pins(order,4)==0);list_is(cfg_pins(),(const char*const[]){"three.desktop","two.desktop",NULL});
 const char*const requested[]={"moved","old","moved",NULL,""};assert(cfg_tray_order(requested,5,0,"moved")==0);assert(cfg_tray_rank("moved",0)==0&&cfg_tray_rank("old",0)==1&&cfg_tray_rank("a",0)==2&&!cfg_tray_hidden("moved")&&cfg_tray_forced_visible("moved"));
 key_list(k,path,"tray","visible",(const char*const[]){"moved","old","a","",NULL});key_list(k,path,"tray","hidden",(const char*const[]){"hidden",NULL});key_list(k,path,"tray","forced-visible",(const char*const[]){"moved","force","force",NULL});
 assert(cfg_tray_order((const char*const[]){"hidden","moved"},2,1,"moved")==0&&cfg_tray_hidden("moved")&&!cfg_tray_forced_visible("moved"));key_list(k,path,"tray","forced-visible",(const char*const[]){"force","force",NULL});
 list_is(cfg_shortcut_aliases("a.desktop"),(const char*const[]){big[0],big[1],big[2],"x",NULL});
 assert(cfg_shortcut_set("a.desktop",3," a, A, K, k, тест, ТЕСТ ")==0);list_is(cfg_shortcut_aliases("a.desktop"),(const char*const[]){"a","K","тест",NULL});
 assert(cfg_shortcut_set("a.desktop",3,"valid,；")==-1);assert(cfg_shortcut_set("a.desktop",3,"a,b,c,d,e,f,g,h,i")==-1);list_is(cfg_shortcut_aliases("a.desktop"),(const char*const[]){"a","K","тест",NULL});
 assert(cfg_shortcut_set("a.desktop",3,"a,b,c,d,e,f,g,h,A")==0);assert(cfg_shortcut_remove_alias("a.desktop",1)==0);list_is(cfg_shortcut_aliases("a.desktop"),(const char*const[]){"a","c","d","e","f","g","h",NULL});
 assert(!cfg_start_places_enabled());assert(g_file_set_contents(legacy,"sections=apps\nsections=places,apps\n",-1,NULL));assert(cfg_start_places_enabled());
 assert(cfg_start_place_set("custom-project","Project",root,"")==0);list_is(cfg_start_places_ids(),(const char*const[]){"home","downloads","documents","custom-project",NULL});
 assert(cfg_start_places_set_ids((const char*const[]){"home","home"},2)==-1);assert(cfg_start_places_set_ids((const char*const[]){"custom-missing"},1)==-1);
 assert(cfg_start_places_set_ids((const char*const[]){"custom-project","documents","home"},3)==0);assert(cfg_start_place_remove("custom-project")==0);list_is(cfg_start_places_ids(),(const char*const[]){"documents","home",NULL});
 assert(cfg_start_place_set("custom-bad","Bad\tLabel",root,"")==-1&&cfg_start_place_set("custom-bad","Bad","/tmp/a://b","")==-1);
 const char*const start[]={"a:a.desktop","a:b.desktop","f:Work"};assert(cfg_start_reorder(start,3,NULL,NULL,NULL)==0);assert(cfg_start_reorder((const char*const[]){"a:a.desktop","a:a.desktop"},2,NULL,NULL,NULL)==-1);
 assert(cfg_start_reorder((const char*const[]){"x:a.desktop"},1,NULL,NULL,NULL)==-1);
 assert(g_remove(path)==0&&g_mkdir(path,0700)==0);assert(cfg_start_reorder((const char*const[]){"a:b.desktop"},1,NULL,NULL,NULL)==-1);
 list_is(cfg_start_order(),(const char*const[]){"a:a.desktop","a:b.desktop","f:Work",NULL});assert(g_rmdir(path)==0&&cfg_save()==0);assert(cfg_start_reorder(start,3,"a.desktop","Work","b.desktop")==0);list_is(cfg_folder_apps("Work"),(const char*const[]){"b.desktop","a.desktop",NULL});assert(cfg_remove_from_folder("Work","a.desktop")==0);list_is(cfg_folder_apps("Work"),(const char*const[]){"b.desktop",NULL});
 cfg_close();cfg_load();list_is(cfg_pins(),(const char*const[]){"three.desktop","two.desktop",NULL});list_is(cfg_start_places_ids(),(const char*const[]){"documents","home",NULL});assert(cfg_tray_hidden("moved"));cfg_close();
 g_key_file_unref(k);g_remove(path);g_remove(legacy);g_rmdir(dir);g_rmdir(root);g_free(path);g_free(legacy);g_free(dir);g_free(root);
 g_print("PASS: native list policies preserve pin/tray order, aliases and limits, Places, Start rollback, lock and theme preferences\n");
}
