#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
int main(void){
 char*root=g_dir_make_tmp("sangui-ui-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();
 assert(cfg_lang_mode()==1&&!cfg_labels()&&cfg_motion());
 uint64_t h=sangui_shm_preview(620,620);assert(h);struct host*s=host(h);s->mode=1;s->result_count=12;s->inside=true;
 s->px=16+147*2+10;s->py=146+104+10;hover_update(s);assert(s->selected==6 && (s->pending&REDRAW));
 s->pending=0;s->px+=3;hover_update(s);assert(s->pending==0);
 s->click_button=0x110;s->click_x=520;s->click_y=31;assert(sangui_shm_menu_event(h,CLICK)==2);
 s->display=(struct wl_display*)1;transition(s);assert(s->animating);s->animation_start=millis()-200;assert(motion_progress(s)>=1);
 cfg_toggle_motion();s->animating=false;transition(s);assert(!s->animating);s->display=NULL;
 sangui_shm_close(h);cfg_close();
 char*dir=g_build_filename(root,"sangui",NULL),*path=g_build_filename(dir,"config.ini",NULL);g_remove(path);g_rmdir(dir);g_rmdir(root);g_free(path);g_free(dir);g_free(root);
 puts("PASS: actual hover selects without click, stable-region motion stays idle, settings entry, bounded animation/reduced-motion");
}
