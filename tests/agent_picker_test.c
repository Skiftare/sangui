#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
int main(void){
 char*root=g_dir_make_tmp("sangui-agent-picker-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();assert(!cfg_set_file_picker_provider(1));
 char*dir=g_build_filename(root,"project directory",NULL);assert(g_mkdir(dir,0700)==0);
 uint64_t h=sangui_shm_preview(432,680);assert(h);sangui_shm_mode(h,71);struct host*s=host(h);s->menu=true;s->inside=true;
 assert(sangui_shm_agent_choose(h,(const uint8_t*)root,strlen(root))==1&&sangui_shm_agent_choose_state(h)==1&&!file_chooser_pending());
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));sangui_shm_agent_choose_draw(h);assert(sangui_shm_present(h)==0);
 // Esc/focus changes and native click routing must not dismiss the drawer or submit its underlying profile.
 s->focused=true;s->pending=0;key_leave(s,NULL,0,NULL);assert(!(s->pending&CLOSED)&&sangui_shm_agent_choose_state(h)==1);
 s->px=170;s->py=90;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(settings_native_text(s));
 settings_native_input(s,FILE_PICK_SELECT_ALL,NULL);settings_native_input(s,FILE_PICK_TEXT,dir);settings_native_input(s,FILE_PICK_ENTER,NULL);
 assert(sangui_shm_agent_choose_state(h)==1);settings_native_input(s,FILE_PICK_OPEN,NULL);
 uint8_t path[256];int n=sangui_shm_agent_choose_result(h,path,sizeof path);assert(n==(int)strlen(dir)&&!memcmp(path,dir,n)&&!s->settings_chooser);
 assert(sangui_shm_agent_choose(h,(const uint8_t*)dir,strlen(dir))==1);settings_native_input(s,FILE_PICK_ESCAPE,NULL);assert(sangui_shm_agent_choose_result(h,path,sizeof path)==-1&&!s->settings_chooser);
 sangui_shm_close(h);cfg_close();g_rmdir(dir);g_free(dir);char*file=g_build_filename(root,"sangui","config.ini",NULL);g_remove(file);g_free(file);file=g_build_filename(root,"sangui",NULL);g_rmdir(file);g_free(file);g_rmdir(root);g_free(root);
 puts("PASS: native modal project-directory selection, focus loss retained drawer, explicit result/cancel and no profile auto-save");
}
