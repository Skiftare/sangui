#include "../native/host.c"
#include <assert.h>

static int activations;
int __wrap_taskbar_activate(const char*key){assert(key&&*key);activations++;return 0;}
static void hits(uint64_t h){
 struct host*s=host(h);s->task_hit_count=0;
 for(int i=0;i<taskbar_count();i++)sangui_shm_panel_task_hit(h,i,100+i*(40+cfg_gap()),40);
}
static void press(struct host*s,int x){s->inside=true;s->px=x;s->py=20;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);}
static void move(struct host*s,int x){pointer_motion(s,NULL,0,wl_fixed_from_int(x),wl_fixed_from_int(20));}
static void release_task(uint64_t h){struct host*s=host(h);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);if(s->pending&CLICK){s->pending&=~CLICK;sangui_shm_panel_click(h);}}

int main(void){
 cfg_load();
 uint64_t panel=sangui_shm_preview(1280,40);assert(panel);
 uint64_t popup=sangui_shm_menu_at(panel,132,82,474,332);assert(popup);
 struct host*p=host(popup);
 assert(wl_display_roundtrip(p->display)>=0&&p->configured);
 assert(sangui_shm_begin(popup)==1);
 sangui_shm_fill(popup,cfg_color(C_BG));
 assert(sangui_shm_present(popup)==0&&wl_display_roundtrip(p->display)>=0);
 assert(!p->focus_manager&&!p->focus_grab && "hover preview must not grab the pointer away from its taskbar");
 struct host*s=host(panel);ipc_preview_drag();taskbar_clear();assert(taskbar_count()==3);hits(panel);
 uint64_t first=taskbar_token(0),last=taskbar_token(2);int dest=120+2*(40+cfg_gap());
 s->inside=true;move(s,120);assert(sangui_shm_group_probe(panel)==first);
 assert(sangui_shm_group_begin(panel,first)==1&&sangui_shm_group_valid(panel));
 press(s,120);assert(sangui_shm_group_panel_busy(panel)&&sangui_shm_group_probe(panel)==0);
 assert(s->pending&REDRAW);assert(!s->task_dragged);
 move(s,dest);assert(s->task_dragged&&sangui_shm_group_panel_busy(panel));
 int32_t info[8];uint64_t ids[3];assert(sangui_shm_task_drag_info(panel,100,40,40+cfg_gap(),3,info,8,ids,3)==3&&info[3]==0);
 release_task(panel);assert(!sangui_shm_group_panel_busy(panel)&&taskbar_token(2)==first&&!activations);
 hits(panel);press(s,120);move(s,dest);pointer_leave(s,NULL,0,NULL);release_task(panel);
 assert(!sangui_shm_group_panel_busy(panel)&&taskbar_token(2)==first&&taskbar_token(1)==last&&!activations);
 // Normal click stays a click, and dragging without a preview uses the same path.
 press(s,120);release_task(panel);assert(activations==1&&taskbar_token(2)==first);
 press(s,dest);move(s,120);release_task(panel);assert(taskbar_token(0)==first&&activations==1);
 sangui_shm_group_stop();sangui_shm_close(popup);sangui_shm_close(panel);cfg_close();
 puts("PASS: native group preview maps without intercepting taskbar presses");
}
