#include "../native/ipc.c"
#include "../native/taskbar.h"
#include "../native/config.h"
#include <assert.h>
#include <glib/gstdio.h>
static void snapshot(const char*json,const char*active){struct json_object*a=json_tokener_parse(json);read_tasks(a,active);json_object_put(a);}
int main(void){
 char*root=g_dir_make_tmp("sangui-taskbar-XXXXXX",NULL);assert(root);
 g_setenv("XDG_CONFIG_HOME",root,1);g_setenv("XDG_DATA_HOME",root,1);g_setenv("XDG_DATA_DIRS",root,1);
 char*apps=g_build_filename(root,"applications",NULL);assert(g_mkdir(apps,0700)==0);
 char*a=g_build_filename(apps,"alpha.desktop",NULL),*b=g_build_filename(apps,"beta.desktop",NULL);
 assert(g_file_set_contents(a,"[Desktop Entry]\nType=Application\nName=Alpha\nExec=/bin/true\nStartupWMClass=AlphaClass\n",-1,NULL));
 assert(g_file_set_contents(b,"[Desktop Entry]\nType=Application\nName=Beta\nExec=/bin/true\n",-1,NULL));
 cfg_load();assert(!cfg_toggle_pin("alpha.desktop")&&!cfg_toggle_pin("beta.desktop"));
 assert(taskbar_count()==2&&!strcmp(taskbar_id(0),"alpha.desktop")&&taskbar_windows(0)==0&&taskbar_pinned(1));
 snapshot("[{\"address\":\"0x10\",\"mapped\":true,\"class\":\"AlphaClass\",\"title\":\"One\"},{\"address\":\"0x11\",\"mapped\":true,\"class\":\"alpha\",\"title\":\"Two\"},{\"address\":\"0x12\",\"mapped\":true,\"class\":\"unknown-window\",\"title\":\"Three\"}]","0x11");
 assert(taskbar_count()==3&&taskbar_windows(0)==2&&taskbar_active(0));assert(!strcmp(taskbar_title(0),"Two"));
 uint64_t alpha_token=taskbar_token(0),beta_token=taskbar_token(1);assert(alpha_token&&beta_token&&alpha_token!=beta_token);
 assert(!strcmp(taskbar_address(0,0),"0x10"));assert(!taskbar_move("app:beta.desktop","app:alpha.desktop"));
 assert(!strcmp(taskbar_id(0),"beta.desktop"));
 snapshot("[{\"address\":\"0x12\",\"mapped\":true,\"class\":\"unknown-window\"},{\"address\":\"0x11\",\"mapped\":true,\"class\":\"alpha\"},{\"address\":\"0x10\",\"mapped\":true,\"class\":\"AlphaClass\"}]","0x10");
 assert(!strcmp(taskbar_key(0),"app:beta.desktop")&&!strcmp(taskbar_address(1,0),"0x10"));
 assert(taskbar_token(0)==beta_token&&taskbar_token(1)==alpha_token);
 taskbar_clear();cfg_close();cfg_load();assert(!strcmp(taskbar_id(0),"beta.desktop"));
 assert(ipc_task_index("0x10")==0&&ipc_task_index("0xdead")==-1);
 assert(ipc_task_close_address("0x10;exec invalid")==-1);
 snapshot("[]","");assert(taskbar_count()==2&&taskbar_windows(0)==0&&ipc_task_index("0x10")==-1);
 snapshot("[{\"address\":\"0x22\",\"mapped\":true,\"class\":\"sangui.settings\",\"title\":\"Sangui Settings\"}]","0x22");
 int settings=taskbar_find("app:sangui.settings.desktop");assert(settings>=0&&!strcmp(taskbar_name(settings),"Sangui Settings"));
 snapshot("[{\"address\":\"0x23\",\"mapped\":true,\"class\":\"sangui.agent-hub\",\"title\":\"Sangui Agent Hub\"}]","0x23");
 int hub=taskbar_find("app:sangui.agent-hub.desktop");assert(hub>=0&&!strcmp(taskbar_name(hub),"Sangui Agent Hub"));
 taskbar_clear();cfg_close();ipc_close();
 char*config=g_build_filename(root,"sangui","config.ini",NULL),*dir=g_build_filename(root,"sangui",NULL);
 g_remove(a);g_remove(b);g_rmdir(apps);g_remove(config);g_rmdir(dir);g_rmdir(root);
 g_free(config);g_free(dir);g_free(a);g_free(b);g_free(apps);g_free(root);
 puts("PASS: persistent pins, app grouping, stable snapshot order, validated window identity");
}
