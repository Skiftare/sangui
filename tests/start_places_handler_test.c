#define _GNU_SOURCE
#include "../native/start_places_open.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <glib/gstdio.h>
int main(int argc,char**argv){
 (void)argv;gboolean valid=argc>1&&!strcmp(argv[1],"valid"),none=argc>1&&!strcmp(argv[1],"none");
 char tmp[]="/tmp/sangui-places-handler-XXXXXX";assert(mkdtemp(tmp));
 char *apps=g_build_filename(tmp,"applications",NULL),*terminal=g_build_filename(apps,"fixture-terminal.desktop",NULL),*manager=g_build_filename(apps,"fixture-manager.desktop",NULL),*custom=g_build_filename(apps,"fixture-custom.desktop",NULL),*mime=g_build_filename(tmp,"mimeapps.list",NULL);
 assert(!g_mkdir(apps,0700));g_setenv("XDG_DATA_HOME",tmp,TRUE);g_setenv("XDG_DATA_DIRS",tmp,TRUE);g_setenv("XDG_CONFIG_HOME",tmp,TRUE);g_setenv("XDG_CONFIG_DIRS",tmp,TRUE);
 assert(g_file_set_contents(terminal,"[Desktop Entry]\nType=Application\nName=Terminal\nExec=/bin/true %U\nTerminal=true\nCategories=System;TerminalEmulator;\nMimeType=inode/directory;\n",-1,NULL));
 assert(g_file_set_contents(manager,"[Desktop Entry]\nType=Application\nName=File Manager\nExec=/bin/true %U\nCategories=System;FileManager;\nMimeType=inode/directory;\n",-1,NULL));
 assert(g_file_set_contents(custom,"[Desktop Entry]\nType=Application\nName=Configured Handler\nExec=/bin/true %U\nMimeType=inode/directory;\n",-1,NULL));
 assert(g_file_set_contents(mime,valid?"[Default Applications]\ninode/directory=fixture-custom.desktop;\n":"[Default Applications]\ninode/directory=fixture-terminal.desktop;\n[Added Associations]\ninode/directory=fixture-terminal.desktop;fixture-manager.desktop;fixture-custom.desktop;\n",-1,NULL));
 if(none){g_remove(manager);g_remove(custom);}
 GAppInfo *a=start_place_select_handler();if(none){assert(!a);assert(start_place_launch_default("file:///tmp",NULL)==START_PLACE_NO_HANDLER);}else{assert(a&&!strcmp(g_app_info_get_id(a),valid?"fixture-custom.desktop":"fixture-manager.desktop"));g_object_unref(a);}
 g_remove(terminal);g_remove(manager);g_remove(custom);g_remove(mime);g_rmdir(apps);g_rmdir(tmp);g_free(apps);g_free(terminal);g_free(manager);g_free(custom);g_free(mime);return 0;
}
