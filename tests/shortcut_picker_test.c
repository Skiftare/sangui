#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
static void check_mode(int mode,const char*dir,const char*icon){
 uint64_t h=sangui_shm_preview(mode==1?480:580,380);assert(h);sangui_shm_mode(h,mode);struct host*s=host(h);s->menu=true;s->inside=true;
 const char*id=mode==1?"fixture-start.desktop":"fixture-runner.desktop";
 open_app_context(s,id,80,50);s->app_context=2;context_place(s);edit_shortcut_field(s,0);
 int row=context_field_row(s),x=s->context_x+s->context_w-26,y=s->context_y+36+row+(row<40?1:19)+8;
 assert(context_icon_browse(s,x,y));s->px=x;s->py=y;assert(pointer_role(s)==POINTER_HAND);
 s->click_x=x;s->click_y=y;s->click_button=0x110;assert(sangui_shm_menu_event(h,CLICK)==3&&s->settings_chooser&&s->edit_field==1);
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));draw_app_context(s);assert(sangui_shm_present(h)==0);
 // Navigate explicitly to the generated fixture, not user data.
 s->px=150;s->py=76;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(settings_native_text(s));
 settings_native_input(s,FILE_PICK_SELECT_ALL,NULL);settings_native_input(s,FILE_PICK_TEXT,icon);settings_native_input(s,FILE_PICK_ENTER,NULL);
 assert(sangui_shm_menu_event(h,REDRAW)==3&&!s->settings_chooser&&!strcmp(s->edit_value,icon));
 assert(!cfg_shortcut_field(id,1));s->keycode=1;assert(sangui_shm_menu_event(h,KEY)==3);char*saved=cfg_shortcut_field(id,1);assert(saved&&!strcmp(saved,icon));g_free(saved);
 assert(shortcut_picker_begin(s));settings_native_input(s,FILE_PICK_ESCAPE,NULL);assert(sangui_shm_menu_event(h,REDRAW)==3&&!s->settings_chooser&&!strcmp(s->edit_value,icon));
 saved=cfg_shortcut_field(id,1);assert(saved&&!strcmp(saved,icon));g_free(saved);sangui_shm_close(h);(void)dir;
}
int main(void){
 char*root=g_dir_make_tmp("sangui-shortcut-picker-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);g_setenv("HOME",root,1);cfg_load();assert(!cfg_set_file_picker_provider(1));
 char*icon=g_build_filename(root,"fixture.png",NULL);assert(g_file_set_contents(icon,"synthetic",-1,NULL));
 check_mode(1,root,icon);check_mode(2,root,icon);cfg_close();g_remove(icon);g_free(icon);char*p=g_build_filename(root,"sangui","config.ini",NULL);g_remove(p);g_free(p);p=g_build_filename(root,"sangui",NULL);g_rmdir(p);g_free(p);g_rmdir(root);g_free(root);
 puts("PASS: Start/Runner icon Browse exact hit, native chooser result requiring explicit Save, cancel retains value");
}
