#define _GNU_SOURCE
#include "../native/config.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <glib/gstdio.h>
#include <unistd.h>
int main(void){
 char tmp[]="/tmp/sangui-start-places-XXXXXX";assert(mkdtemp(tmp));assert(!setenv("XDG_CONFIG_HOME",tmp,1));cfg_load();
 assert(cfg_start_places_enabled()&&cfg_start_grid_rows()==3);assert(cfg_set_start_grid_rows(5)<0);assert(!cfg_set_start_grid_rows(4));char **ids=cfg_start_places_ids();assert(g_strv_length(ids)==3&&!strcmp(ids[0],"home"));g_strfreev(ids);
 assert(cfg_start_place_set("custom-bad","Bad","https://example.com","folder")<0);
 assert(cfg_start_place_set("custom-bad","Bad","relative","folder")<0);assert(cfg_start_place_set("custom-bad","Bad",tmp,"/tmp/unsafe.svg")<0);
 assert(cfg_start_place_set("custom-project","Project",tmp,"folder")==0);ids=cfg_start_places_ids();assert(g_strv_length(ids)==4&&!strcmp(ids[3],"custom-project"));g_strfreev(ids);
 char *path=cfg_start_place_path("custom-project");assert(path&&!strcmp(path,tmp));g_free(path);
 const char *reorder[]={"custom-project","documents","home"};assert(!cfg_start_places_set_ids(reorder,3));
 assert(!cfg_start_places_set_enabled(0));cfg_close();cfg_load();assert(!cfg_start_places_enabled()&&cfg_start_grid_rows()==4);ids=cfg_start_places_ids();assert(g_strv_length(ids)==3&&!strcmp(ids[0],"custom-project")&&!strcmp(ids[1],"documents"));g_strfreev(ids);
 assert(!cfg_start_place_remove("custom-project"));ids=cfg_start_places_ids();assert(g_strv_length(ids)==2);g_strfreev(ids);assert(!cfg_start_place_path("custom-project"));cfg_close();
 return 0;
}
