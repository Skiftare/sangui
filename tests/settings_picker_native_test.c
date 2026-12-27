#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
int main(int argc,char**argv){
 char*root=g_dir_make_tmp("sangui-native-picker-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();
 char*file=g_build_filename(root,"image.png",NULL),*other=g_build_filename(root,"other.png",NULL);gsize len=0;
 guchar*data=g_base64_decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jRKoAAAAASUVORK5CYII=",&len);
 assert(g_file_set_contents(file,(char*)data,len,NULL)&&g_file_set_contents(other,(char*)data,len,NULL));g_free(data);assert(cfg_set_profile_avatar(file)==0);assert(cfg_set_file_picker_provider(1)==0);
 uint64_t h=sangui_shm_preview(900,680);assert(h);struct host*s=host(h);sangui_shm_mode(h,3);settings_navigate(s,SG_PROFILE,1);
 assert(settings_picker_begin(s,SET_PROFILE_AVATAR)&&settings_picker_native(s)&&!file_chooser_pending());assert(settings_content_hidden(s));
 assert(sangui_shm_begin(h)==1);sangui_shm_settings(h);assert(sangui_shm_present(h)==0);
 if(argc==2)assert(sangui_shm_save(h,(const uint8_t*)argv[1],strlen(argv[1]))==0);
 s->inside=true;s->px=290;s->py=173;assert(pointer_role(s)==POINTER_TEXT);
 pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);
 assert(settings_native_text(s));settings_native_input(s,FILE_PICK_SELECT_ALL,NULL);settings_native_input(s,FILE_PICK_TEXT,other);settings_native_input(s,FILE_PICK_ENTER,NULL);
 assert(sangui_shm_settings_event(h,0)==1&&!s->settings_chooser);
 char*a=cfg_profile_avatar();assert(!strcmp(a,other));g_free(a);
 assert(settings_picker_begin(s,SET_PROFILE_AVATAR));settings_native_input(s,FILE_PICK_ESCAPE,NULL);
 assert(sangui_shm_settings_event(h,0)==1&&!s->settings_chooser);
 a=cfg_profile_avatar();assert(!strcmp(a,other));g_free(a);
 sangui_shm_close(h);icons_clear();cfg_close();g_remove(file);g_remove(other);g_free(file);g_free(other);
 file=g_build_filename(root,"sangui","config.ini",NULL);g_remove(file);g_free(file);file=g_build_filename(root,"sangui",NULL);g_rmdir(file);g_free(file);g_rmdir(root);g_free(root);
 return 0;
}
