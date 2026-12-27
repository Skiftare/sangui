#include "../native/host.c"
#include <assert.h>
int main(void){
 cfg_load();uint64_t h=sangui_shm_preview(300,300);assert(h);struct host*s=host(h);s->mode=74;
 sangui_shm_cursor_region(h,8,8,32,28,POINTER_HAND);
 sangui_shm_cursor_region(h,44,8,32,28,POINTER_HAND);
 sangui_shm_cursor_region(h,80,8,32,28,POINTER_DEFAULT);
 s->inside=true;s->px=10;s->py=10;s->pending=0;feedback_update(s);assert(s->pending&REDRAW);
 assert(sangui_shm_control_color(h,8,8,32,28,0x151515,0x343434,0x575757)==0x343434);
 s->pending=0;s->px=11;feedback_update(s);assert(!s->pending);
 pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);assert(s->control_down);
 assert(sangui_shm_control_color(h,8,8,32,28,0x151515,0x343434,0x575757)==0x575757);
 s->px=46;feedback_update(s);assert(!s->control_down);
 pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(!(s->pending&CLICK));
 pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(s->pending&CLICK);
 s->pending=0;s->px=82;feedback_update(s);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(!(s->pending&CLICK));
 s->px=10;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_PRESSED);pointer_leave(s,NULL,0,NULL);s->inside=true;pointer_button(s,NULL,0,0,0x110,WL_POINTER_BUTTON_STATE_RELEASED);assert(!(s->pending&CLICK));
 s->inside=true;s->px=10;s->py=10;sangui_shm_control_tip(h,8,8,32,28,(const uint8_t*)"Previous month",14);assert(s->control_tip_at&&!s->control_tip_ready&&caret_timeout(s,-1)<=450);
 s->control_tip_at=millis();s->pending=0;caret_tick(s);assert(s->control_tip_ready&&(s->pending&REDRAW));s->pending=0;caret_tick(s);assert(!s->pending);
 s->px=46;feedback_update(s);assert(!s->control_tip_at&&!s->control_tip_ready);
 assert(reorder_slot(0,0,2)==2&&reorder_slot(1,0,2)==0&&reorder_slot(2,0,2)==1&&reorder_slot(1,2,0)==2);
 assert(drag_sample(0,100,100,150,100)==88&&drag_sample(0,100,100,200,100)==100);
 struct control_feedback f={.rect={8,8,32,28,POINTER_HAND},.from=0,.to=1,.at=100,.duration=100};double v=feedback_sample(&f,150);assert(v>.8&&v<.9);
 f.from=v;f.to=2;f.at=150;f.duration=75;assert(feedback_sample(&f,150)==v&&feedback_sample(&f,225)==2);
 s->inside=false;feedback_update(s);assert(!feedback_frames(s));sangui_shm_close(h);cfg_close();puts("PASS: registered control hover/press, gap/disabled/leave cancellation, same-hit idle and interruptible timing");
}
