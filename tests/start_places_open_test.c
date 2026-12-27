#define _GNU_SOURCE
#include "../native/start_places_open.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <glib/gstdio.h>
static int capture(const char*uri,void*data){char**out=data;*out=g_strdup(uri);return 0;}
int main(void){
 char tmp[]="/tmp/sangui-places-open-XXXXXX";assert(mkdtemp(tmp));
 char *download=g_build_filename(tmp,"Downloads",NULL),*custom=g_build_filename(tmp,"My Project#%",NULL);assert(!g_mkdir(download,0700)&&!g_mkdir(custom,0700));
 char*uri=NULL;assert(!start_place_open_path(tmp,capture,&uri)&&g_str_has_prefix(uri,"file:///tmp/"));g_free(uri);
 assert(!start_place_open_path(download,capture,&uri)&&g_str_has_suffix(uri,"/Downloads"));g_free(uri);
 assert(!start_place_open_path(custom,capture,&uri)&&g_str_has_suffix(uri,"/My%20Project%23%25"));g_free(uri);uri=NULL;
 assert(start_place_open_path("https://example.com",capture,&uri)<0&&!uri);
 assert(start_place_open_path("/missing/dir",capture,&uri)<0&&!uri);
 assert(start_place_open_path("relative path",capture,&uri)<0&&!uri);
 g_rmdir(custom);g_rmdir(download);g_rmdir(tmp);g_free(custom);g_free(download);return 0;
}
