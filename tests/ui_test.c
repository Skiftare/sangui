#include "../native/host.c"
#include <assert.h>
#include <glib/gstdio.h>
static int runner_protocol_fixture(void){
 cfg_load();struct host parent={.width=1920,.height=40};
 parent.outputs[0]=(struct output){.wl=(struct wl_output*)1,.name=5,.entered=true,.scale=1,.logical_h=1080};
 uint64_t h=open_layer(362,2,&parent,670,580);assert(h);struct host*s=host(h);
 assert(wl_display_roundtrip(s->display)>=0&&s->configured&&s->height==362);
 strcpy(s->query,"fixture");
 const int extents[]={60,100,194,292,130,60,362,60,110,110};
 for(unsigned i=0;i<sizeof(extents)/sizeof(*extents);i++){
   sangui_shm_runner_frame(h,extents[i],0);
   // A stray resize request must not change the runner's logical surface.
   sangui_shm_resize_popup(h,580,extents[i],670);
   assert(s->requested_h==362&&s->configured&&s->height==362);
   assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));
   sangui_shm_runner_entry(h,runner_bottom(s)?302:0);
   if(i==8)open_app_context(s,"org.example.App.desktop",556,runner_bottom(s)?282:90);
   if(i==9)s->app_context=0;
   draw_app_context(s);
   assert(sangui_shm_present(h)==0&&wl_display_roundtrip(s->display)>=0);
 }
 sangui_shm_close(h);cfg_close();return 0;
}
int main(int argc,char**argv){
 if(argc==2&&!strcmp(argv[1],"runner-protocol"))return runner_protocol_fixture();
 char*root=g_dir_make_tmp("sangui-ui-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,1);cfg_load();
 assert(cfg_lang_mode()==1&&!cfg_labels()&&cfg_motion());
 ipc_preview();cfg_set_lang(0);assert(language_width()>44&&language_width()<142&&mod_width(M_LANGUAGE)==language_width());cfg_set_lang(1);assert(mod_width(M_LANGUAGE)==44);ipc_close();
 uint64_t h=sangui_shm_preview(620,620);assert(h);struct host*s=host(h);s->mode=1;s->result_count=12;s->inside=true;
 s->px=16+147*2+10;s->py=146+104+10;hover_update(s);assert(s->selected==6 && (s->pending&REDRAW));
 s->pending=0;s->px+=3;hover_update(s);assert(s->pending==0);
 s->click_button=0x110;s->click_x=520;s->click_y=31;assert(sangui_shm_menu_event(h,CLICK)==2);
 s->display=(struct wl_display*)1;transition(s);assert(s->animating);s->animation_start=millis()-200;assert(motion_progress(s)>=1);
 cfg_toggle_motion();s->animating=false;transition(s);assert(!s->animating);s->display=NULL;
 /* Hover must not restart a progress-like stripe at the top of a popup. */
 s->display=NULL;assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));
 s->animating=false;sangui_shm_header_rule(h);struct buffer*rendered=s->drawing;assert(sangui_shm_present(h)==0);
 uint32_t first_pixel=((uint32_t*)rendered->pixels)[300];
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));
 s->animating=true;s->animation_start=millis();sangui_shm_header_rule(h);rendered=s->drawing;assert(sangui_shm_present(h)==0);
 assert(((uint32_t*)rendered->pixels)[300]==first_pixel);
 s->module_count=1;s->module_id[0]=M_TRAY;s->module_x[0]=500;s->module_w[0]=26;
 assert(sangui_shm_popup_center(h,6)==513);
 s->module_x[0]=20;assert(sangui_shm_popup_center(h,6)==33);
 uint32_t a[16]={0},b[16]={0};
 struct buffer before={.pixels=a,.w=4,.h=4,.stride=16},after={.pixels=b,.w=4,.h=4,.stride=16};
 struct damage d=frame_damage(&before,&after);assert(d.w==0&&d.h==0);
 b[5]=0xffffff;b[10]=0x123456;d=frame_damage(&before,&after);assert(d.x==1&&d.y==1&&d.w==2&&d.h==2);
 d=frame_damage(&after,&after);assert(d.w==4&&d.h==4);
 open_app_context(s,"org.example.App.desktop",540,580);assert(s->app_context==1&&s->context_x+236<=s->width&&s->context_y+180<=s->height);
 s->click_x=s->context_x+18;s->click_y=s->context_y+32+28+12;s->click_button=0x110;
 assert(app_context_event(s,CLICK)==3&&cfg_is_pin("org.example.App.desktop")&&s->app_context==0);
 open_app_context(s,"org.example.App.desktop",20,180);s->context_selection=3;s->keycode=1;
 assert(app_context_event(s,KEY)==0&&s->app_context==2);
 strcpy(s->edit_value,"Custom label");assert(app_context_event(s,KEY)==3);
 char*name=cfg_shortcut_field("org.example.App.desktop",0);assert(name&&!strcmp(name,"Custom label"));g_free(name);
 uint64_t runner=sangui_shm_preview(580,362);assert(runner);struct host*r=host(runner);sangui_shm_mode(runner,2);
 sangui_shm_runner_frame(runner,110,0);open_app_context(r,"org.example.App.desktop",540,90);
 assert(sangui_shm_begin(runner)==1);sangui_shm_fill(runner,cfg_color(C_BG));draw_app_context(r);
 struct buffer*foreground=r->drawing;assert(sangui_shm_present(runner)==0);
 assert(r->context_y+150>110);
 uint32_t menu_pixel=((uint32_t*)foreground->pixels)[foreground->stride/4*(r->context_y+150)+r->context_x+30];assert((menu_pixel>>24)==255);
 sangui_shm_close(runner);
 uint64_t narrow=sangui_shm_preview(320,260);assert(narrow);struct host*nr=host(narrow);sangui_shm_mode(narrow,2);
 open_app_context(nr,"org.example.App.desktop",315,245);assert(nr->context_x>=8&&nr->context_y>=8&&nr->context_x+nr->context_w<=312&&nr->context_y+nr->context_h<=252);
 nr->app_context=2;context_place(nr);assert(nr->context_x+nr->context_w<=312&&nr->context_y+nr->context_h<=252);
 sangui_shm_close(narrow);
 s->app_context=0;s->mode=1;s->pending=0;pointer_leave(s,NULL,0,NULL);assert(!(s->pending&CLOSED));grab_cleared(s,NULL);assert(s->pending&CLOSED);
 s->mode=1;start_code_event(s,1,true);uint64_t abstract=sangui_shm_start_code_pop(h);assert((abstract&127)==1&&(abstract&128)!=0);start_code_event(s,0,false);assert((sangui_shm_start_code_pop(h)&255)==0);s->mode=2;assert(sangui_shm_start_code_pop(h)==0);
 s->mode=70;s->width=480;s->height=560;s->inside=true;
 sangui_shm_cursor_region(h,426,0,54,39,POINTER_HAND);s->px=450;s->py=18;assert(pointer_role(s)==POINTER_HAND);
 s->px=220;s->py=70;assert(pointer_role(s)==POINTER_DEFAULT);s->cursor_hit_count=0;
 s->mode=3;s->pending=0;key_leave(s,NULL,0,NULL);assert(!(s->pending&CLOSED));
 s->width=900;s->height=680;assert(settings_origin(s)==240&&settings_rows(s)==11);
 uint64_t fresh=sangui_shm_preview(900,680);assert(fresh);struct host*settings=host(fresh);sangui_shm_mode(fresh,3);settings->inside=true;
 pointer_motion(settings,NULL,0,wl_fixed_from_int(450),wl_fixed_from_int(220));assert(!settings->widget_dragged&&settings->widget_zone==-1);sangui_shm_close(fresh);
 s->widget_zone=-1;s->inside=true;s->settings_tab=0;
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));sangui_shm_designer_begin(h);sangui_shm_designer_zone(h,1,208,140,184,124);
 sangui_shm_designer_module(h,M_START,1,212,164,55,42);
 sangui_shm_designer_module(h,M_SETTINGS,-1,472,362,109,52);sangui_shm_designer_end(h);assert(sangui_shm_present(h)==0);
 s->px=740;s->py=380;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);assert(s->pressed_widget==M_SETTINGS);
 pointer_motion(s,NULL,0,wl_fixed_from_int(480),wl_fixed_from_int(185));assert(s->widget_dragged);
 pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(sangui_shm_settings_event(h,CLICK)==1&&module_pos(M_SETTINGS)>=0&&cfg_zone(M_SETTINGS)==1);
 assert(cfg_panel_undo()==0&&module_pos(M_SETTINGS)<0);
 s->px=270;s->py=148;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);assert(s->widget_zone==0&&!s->pressed_widget);
 pointer_motion(s,NULL,0,wl_fixed_from_int(459),wl_fixed_from_int(148));assert(s->widget_dragged);
 pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(sangui_shm_settings_event(h,CLICK)==1&&cfg_zone(M_WORKSPACES)==1);assert(cfg_panel_undo()==0&&cfg_zone(M_WORKSPACES)==0);
 pointer_motion(s,NULL,0,wl_fixed_from_int(500),wl_fixed_from_int(230));assert(!s->widget_dragged&&s->widget_zone==-1);
 s->px=480;s->py=185;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);assert(s->pressed_widget==M_START);
 pointer_motion(s,NULL,0,wl_fixed_from_int(920),wl_fixed_from_int(560));pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(sangui_shm_settings_event(h,CLICK)==0&&module_pos(M_START)>=0&&cfg_zone(M_START)==1);

 s->next_width=900;s->next_height=680;top_configure(s,NULL,1000,700,NULL);assert(s->next_width==1000&&s->next_height==700);top_configure(s,NULL,0,0,NULL);assert(s->next_width==1000);
 s->width=620;s->height=620;s->mode=1;s->animating=false;
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,0x204060);struct buffer*alpha=s->drawing;assert(sangui_shm_present(h)==0);
 uint32_t px=((uint32_t*)alpha->pixels)[alpha->stride/4*10+60];assert((px>>24)>=244&&(px>>24)<=245);assert((px>>16&255)>=30&&(px>>16&255)<=31);
 cfg_cycle_effect_preset();assert(cfg_surface_opacity(1)==100);
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,0x204060);alpha=s->drawing;assert(sangui_shm_present(h)==0);assert(((uint32_t*)alpha->pixels)[alpha->stride/4*10+60]==0xff204060);
 s->mode=0;s->inside=true;s->pointer_pressed=false;ipc_preview_count(2);taskbar_preview_separate();
 s->task_hit_count=1;s->task_hits[0].x=100;s->task_hits[0].w=40;snprintf(s->task_hits[0].key,sizeof s->task_hits[0].key,"%s",taskbar_key(0));s->px=110;
 uint64_t token=sangui_shm_hover_identity(h);assert(token&&sangui_shm_hover_identity(h)==token);
 g_unsetenv("HYPRLAND_INSTANCE_SIGNATURE");assert(sangui_shm_hover_step(h,token)==1&&sangui_shm_hover_height()==72);
 s->pointer_pressed=true;snprintf(s->hover_block,sizeof s->hover_block,"%s",s->task_hits[0].key);assert(!sangui_shm_hover_identity(h));s->pointer_pressed=false;
 assert(!sangui_shm_hover_identity(h));s->inside=false;assert(!sangui_shm_hover_identity(h));s->inside=true;
 assert(sangui_shm_hover_identity(h)!=token);sangui_shm_hover_cancel();taskbar_clear();ipc_close();
 cfg_toggle_motion();s->mode=1;s->width=620;s->height=620;s->entry_focus=true;s->app_context=0;
 sangui_shm_query(h,(const uint8_t*)"абв",6);s->cursor[0]=s->anchor[0]=2;s->focused=true;caret_reset(s);
 assert(caret_eligible(s)&&s->caret_on&&caret_timeout(s,-1)<=500);
 s->caret_deadline=millis()-1;caret_tick(s);assert(!s->caret_on);s->focused=false;assert(caret_timeout(s,-1)==-1);
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));search_box(s,false);assert(sangui_shm_present(h)==0);
 assert(input_click(s,s->input_x+(int)s->input_advances[2],s->input_y+15));uint8_t edit[16];uint64_t edit_code=sangui_shm_edit_pop(h,edit,16);assert((edit_code&255)==10&&((edit_code>>24)&255)==4);
 tray_menu_preview();s->mode=4;s->width=sangui_shm_tray_menu_width();s->height=sangui_shm_tray_menu_height();assert(s->height==176&&tray_menu_pick(s,44,7)==0&&tray_menu_pick(s,44,85)==-1&&tray_menu_pick(s,44,110)==-1);
 tray_overflow_preview();s->mode=0;s->height=40;s->module_count=1;s->module_id[0]=M_TRAY;s->module_x[0]=410;s->module_w[0]=(tray_count()+1)*TRAY_SLOT;s->px=420;s->py=20;s->task_hit_count=0;s->hover_block[0]=0;s->pointer_pressed=false;
 token=sangui_shm_hover_identity(h);assert(token&&s->hover_tray==tray_token(0,0));assert(sangui_shm_hover_step(h,token)==1&&sangui_shm_hover_height()==42);assert(sangui_shm_popup_center(h,10)==423);
 sangui_shm_hover_cancel();s->mode=6;s->width=144;s->height=80;s->tray_scroll[1]=0;assert(overflow_slot(s,8,8)==0&&overflow_slot(s,40,40)==5&&overflow_slot(s,16,75)==-1);
  tray_overflow_preview_count(1);s->popup_left=100;s->mode=6;s->width=48;s->height=48;s->inside=true;s->px=s->py=24;s->tray_scroll[1]=0;
 uint64_t panel=sangui_shm_preview(1280,40);assert(panel);uint64_t hidden=sangui_shm_hover_hidden(panel,h);assert(hidden&&host(panel)->hover_tray_group==1&&host(panel)->hover_task_x==124&&host(panel)->hover_bottom_margin==50);
 assert(sangui_shm_hover_width(panel)>=80&&sangui_shm_hover_width(panel)<180&&sangui_shm_hover_step(panel,hidden)==1);
 sangui_shm_hover_cancel();sangui_shm_close(panel);
 tray_close();sangui_shm_close(h);cfg_close();
 char*dir=g_build_filename(root,"sangui",NULL),*path=g_build_filename(dir,"config.ini",NULL);g_remove(path);g_rmdir(dir);g_rmdir(root);g_free(path);g_free(dir);g_free(root);
 puts("PASS: actual hover selects without click, stable-region motion stays idle, settings entry, bounded animation/reduced-motion");
}
