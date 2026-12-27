#include "../native/config.h"
#include <assert.h>
#include <glib/gstdio.h>
#include <string.h>
int main(void){
 char*root=g_dir_make_tmp("sangui-picker-paths-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();
 assert(cfg_file_picker_provider()==0);assert(cfg_set_file_picker_provider(1)==0);assert(cfg_set_file_picker_provider(2)==-1);
 assert(cfg_set_background_path("https://example.com/image.png")==-1);
 assert(cfg_set_wallpaper_path(root)==-1);
 char*bad=g_build_filename(root,"image.png",NULL);assert(g_file_set_contents(bad,"<svg/>",-1,NULL));assert(cfg_set_background_path(bad)==-1);g_remove(bad);
 gsize len=0;guchar*data=g_base64_decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jRKoAAAAASUVORK5CYII=",&len);
 assert(g_file_set_contents(bad,(char*)data,len,NULL));g_free(data);assert(cfg_set_background_path(bad)==0);assert(cfg_set_wallpaper_path(bad)==0);
 char*b=cfg_background_path(),*w=cfg_wallpaper_path();assert(!strcmp(b,bad)&&!strcmp(w,bad));g_free(b);g_free(w);
 cfg_close();cfg_load();assert(cfg_file_picker_provider()==1);assert(cfg_set_file_picker_provider(0)==0);b=cfg_background_path();w=cfg_wallpaper_path();assert(!strcmp(b,bad)&&!strcmp(w,bad));g_free(b);g_free(w);cfg_close();
 g_remove(bad);g_free(bad);char*p=g_build_filename(root,"sangui","config.ini",NULL);g_remove(p);g_free(p);
 p=g_build_filename(root,"sangui",NULL);g_rmdir(p);g_free(p);g_rmdir(root);g_free(root);
 return 0;
}
