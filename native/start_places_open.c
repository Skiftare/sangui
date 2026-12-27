#include "start_places_open.h"
#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>
#include <string.h>
int start_place_open_path(const char *path,StartPlaceLaunch launch,void *data){
 if(!path||!launch||!g_path_is_absolute(path)||strstr(path,"://")||!g_file_test(path,G_FILE_TEST_IS_DIR))return -1;
 char *uri=g_filename_to_uri(path,NULL,NULL);if(!uri)return -1;int rc=launch(uri,data);g_free(uri);return rc;
}
static gboolean category(GAppInfo *app,const char *name){
 if(!G_IS_DESKTOP_APP_INFO(app))return FALSE;const char *cats=g_desktop_app_info_get_categories(G_DESKTOP_APP_INFO(app));if(!cats)return FALSE;
 size_t n=strlen(name);for(const char*p=cats;*p;){const char*end=strchr(p,';');size_t len=end?(size_t)(end-p):strlen(p);if(len==n&&!strncmp(p,name,n))return TRUE;if(!end)break;p=end+1;}return FALSE;
}
static gboolean terminal_handler(GAppInfo *app){
 return G_IS_DESKTOP_APP_INFO(app)&&(g_desktop_app_info_get_boolean(G_DESKTOP_APP_INFO(app),"Terminal")||(category(app,"TerminalEmulator")&&!category(app,"FileManager")));
}
static gboolean directory_handler(GAppInfo *app){return app&&!terminal_handler(app)&&(g_app_info_supports_files(app)||g_app_info_supports_uris(app));}
static GAppInfo *find_file_manager(GList *apps){GAppInfo*out=NULL;for(GList*l=apps;l;l=l->next){GAppInfo*a=l->data;if(directory_handler(a)&&category(a,"FileManager")){out=g_object_ref(a);break;}}g_list_free_full(apps,g_object_unref);return out;}
GAppInfo *start_place_select_handler(void){
 GAppInfo *handler=g_app_info_get_default_for_type("inode/directory",FALSE);if(handler&&!directory_handler(handler))g_clear_object(&handler);
 if(!handler)handler=find_file_manager(g_app_info_get_all_for_type("inode/directory"));
 if(!handler)handler=find_file_manager(g_app_info_get_all());return handler;
}
int start_place_launch_default(const char *uri,void *data){(void)data;
 GAppInfo *handler=start_place_select_handler();if(!handler)return START_PLACE_NO_HANDLER;
 GFile*file=g_file_new_for_uri(uri);GList one={.data=file};GError*error=NULL;gboolean ok=g_app_info_launch(handler,&one,NULL,&error);
 g_clear_error(&error);g_object_unref(file);g_object_unref(handler);return ok?0:START_PLACE_LAUNCH_FAILED;
}
