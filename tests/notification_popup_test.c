#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
int main(void){
 char*root=g_dir_make_tmp("sangui-notice-popup-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();assert(cfg_notification_bell_left());
 uint64_t bar=sangui_shm_preview(1280,40);assert(bar);struct host*p=host(bar);p->mode=0;p->module_count=1;p->module_id[0]=M_CLOCK;p->module_x[0]=1040;p->module_w[0]=108;p->click_button=0x110;p->click_x=1058;p->click_y=20;
 assert(sangui_shm_panel_click(bar)==80&&p->popup_x==1058);p->click_x=1112;assert(sangui_shm_panel_click(bar)==74&&p->popup_x==1112);
 uint64_t center=sangui_shm_preview(400,526);assert(center);struct host*s=host(center);s->mode=80;s->menu=true;s->inside=s->focused=true;s->hover_zone=-1;
 sangui_shm_cursor_region(center,20,20,80,32,POINTER_HAND);
 pointer_leave(p,NULL,0,NULL);key_leave(s,NULL,0,NULL);assert(!(s->pending&CLOSED));
 pointer_enter(s,NULL,25,NULL,wl_fixed_from_int(40),wl_fixed_from_int(30));assert(s->inside&&!(s->pending&CLOSED));
 pointer_motion(s,NULL,0,wl_fixed_from_int(42),wl_fixed_from_int(30));s->pending=0;
 pointer_motion(s,NULL,0,wl_fixed_from_int(43),wl_fixed_from_int(30));assert(!s->pending);
 pointer_leave(s,NULL,0,NULL);assert(!(s->pending&CLOSED));grab_cleared(s,NULL);assert(s->pending&CLOSED);
 s->pending=0;s->xkb=xkb_context_new(XKB_CONTEXT_NO_FLAGS);struct xkb_rule_names rules={.layout="us"};s->keymap=xkb_keymap_new_from_names(s->xkb,&rules,XKB_KEYMAP_COMPILE_NO_FLAGS);s->keys=xkb_state_new(s->keymap);key_event(s,NULL,0,0,1,WL_KEYBOARD_KEY_STATE_PRESSED);assert(s->pending&CLOSED);
 sangui_shm_close(center);sangui_shm_close(bar);cfg_close();
 char*dir=g_build_filename(root,"sangui",NULL),*file=g_build_filename(dir,"config.ini",NULL);assert(g_mkdir_with_parents(dir,0700)==0&&g_file_set_contents(file,"[notifications]\nbell-side=right\n",-1,NULL));cfg_load();assert(!cfg_notification_bell_left());cfg_close();g_remove(file);g_rmdir(dir);g_rmdir(root);g_free(file);g_free(dir);g_free(root);
 puts("PASS: default left bell and separate clock hit, pointer transfer/no idle hover redraw, outside focus-grab and Esc dismissal, explicit right-side preference");
}
