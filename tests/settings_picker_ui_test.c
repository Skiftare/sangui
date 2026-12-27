#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
/* Mock the transport, not Settings. Production portal integration is separately tested. */
struct FileChooser {int state,kind;char path[4096];};
static struct FileChooser *last;
FileChooser *file_chooser_begin(int kind,const char *current,const char *title,const char *parent){
 (void)current;(void)title;(void)parent;last=g_new0(FileChooser,1);last->kind=kind;last->state=1;return last;
}
int file_chooser_state(const FileChooser*f){return f->state;}
const char*file_chooser_path(const FileChooser*f){return f->path;}
void file_chooser_cancel(FileChooser*f){f->state=3;}
void file_chooser_free(FileChooser*f){if(last==f)last=NULL;g_free(f);}
int file_chooser_pending(void){return last&&last->state==1;}
int main(void){
 char*root=g_dir_make_tmp("sangui-picker-ui-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();
 char*file=g_build_filename(root,"image.png",NULL);gsize len=0;guchar*data=g_base64_decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jRKoAAAAASUVORK5CYII=",&len);assert(g_file_set_contents(file,(char*)data,len,NULL));g_free(data);
 uint64_t h=sangui_shm_preview(900,680);assert(h);struct host*s=host(h);sangui_shm_mode(h,3);settings_navigate(s,SG_PROFILE,1);s->inside=true;
 assert(sangui_shm_begin(h)==1);sangui_shm_settings(h);sangui_shm_setting_begin(h);sangui_shm_setting_register(h,SET_PROFILE_AVATAR,SETTING_TEXT,1,544,288,260,32);
 assert(s->setting_hit_count==2&&s->setting_hits[1].kind==SETTING_BROWSE);assert(sangui_shm_present(h)==0);
 s->click_x=790;s->click_y=300;s->click_button=0x110;assert(sangui_shm_settings_event(h,CLICK)==1&&last&&last->kind==FILE_CHOOSE_AVATAR);
 g_strlcpy(last->path,file,sizeof last->path);last->state=2;assert(sangui_shm_settings_event(h,0)==1&&!last);
 char*avatar=cfg_profile_avatar();assert(!strcmp(avatar,file));g_free(avatar);
 assert(settings_picker_begin(s,SET_PROFILE_AVATAR));last->state=3;assert(sangui_shm_settings_event(h,0)==1&&!last);
 avatar=cfg_profile_avatar();assert(!strcmp(avatar,file));g_free(avatar);
 assert(settings_picker_begin(s,SET_PROFILE_AVATAR));settings_navigate(s,SG_STYLE,0);assert(!last);
 assert(cfg_set_file_picker_provider(1)==0);assert(!settings_picker_begin(s,SET_BG)&&!last);assert(cfg_set_file_picker_provider(0)==0);
 sangui_shm_close(h);icons_clear();cfg_close();g_remove(file);g_free(file);file=g_build_filename(root,"sangui","config.ini",NULL);g_remove(file);g_free(file);file=g_build_filename(root,"sangui",NULL);g_rmdir(file);g_free(file);g_rmdir(root);g_free(root);
 return 0;
}
