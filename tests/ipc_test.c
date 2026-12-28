#include "../native/ipc.c"
#include <assert.h>
static void check_niri_focus(void){
 const char*replies[]={"{\"Ok\":\"Handled\"}","{\"Err\":\"workspace not found\"}",
  "{\"Ok\":\"Workspaces\"}","{\"Ok\":null}","{\"Ok\":\"Handled\\u0000extra\"}","{\"Ok\":\"Handled\",\"Err\":\"failed\"}","[]","null","not json",""};
 for(size_t i=0;i<sizeof replies/sizeof *replies;i++){
  struct json_object*r=json_tokener_parse(replies[i]);assert(niri_action_handled(r)==(i==0));
  if(r)json_object_put(r);
 }
}
int main(void){
 check_niri_focus();
 niri_event("{\"WorkspacesChanged\":{\"workspaces\":[{\"id\":42,\"idx\":1,\"is_focused\":true},{\"id\":43,\"idx\":2,\"is_focused\":false}]}}");
 assert(ipc_count()==2 && ipc_active(0) && !strcmp(ipc_label(1),"2"));
 niri_event("{\"WorkspaceActivated\":{\"id\":43,\"focused\":true}}");
 assert(ipc_active(1) && !ipc_active(0));
 niri_event("{\"KeyboardLayoutsChanged\":{\"keyboard_layouts\":{\"names\":[\"English (US)\",\"Russian\"],\"current_idx\":0}}}");
 assert(!strcmp(ipc_layout(),"English (US)"));
 niri_event("{\"KeyboardLayoutSwitched\":{\"idx\":1}}");
 assert(!strcmp(ipc_layout(),"Russian"));
 niri_event("{\"WindowsChanged\":{\"windows\":[{\"id\":7,\"title\":\"Test Window\",\"is_focused\":true}]}}");
 assert(!strcmp(ipc_title(),"Test Window"));
 niri_event("{\"WindowClosed\":{\"id\":7}}");assert(!strcmp(ipc_title(),""));
 assert(!niri_event("{\"UnknownFutureEvent\":{}}")); assert(ipc_count()==2);
 ipc_close();assert(ipc_count()==0 && !strcmp(ipc_layout(),"—"));
 struct json_object*a=json_tokener_parse("[{\"id\":4},{\"id\":2}]");
 read_ws(a,4,false);assert(ipc_count()==2 && ipc_active(1) && !strcmp(ipc_label(0),"2"));json_object_put(a);
 a=json_tokener_parse("[{\"address\":\"0x2a\",\"mapped\":true,\"class\":\"telegram\",\"title\":\"Test\"},{\"address\":\"0x2b\",\"mapped\":true,\"hidden\":true},{\"address\":\"invalid\",\"mapped\":true}]");
 read_tasks(a,"0x2a");assert(ipc_task_count()==1 && ipc_task_active(0) && !strcmp(ipc_task_class(0),"telegram"));json_object_put(a);
 a=json_tokener_parse("{\"id\":4,\"tiledLayout\":\"scrolling\"}");read_wm_layout(a);assert(!strcmp(ipc_wm_layout(),"scrolling"));json_object_put(a);
 a=json_tokener_parse("{\"id\":5,\"tiledLayout\":\"dwindle\",\"layout\":\"scrolling\"}");read_wm_layout(a);assert(!strcmp(ipc_wm_layout(),"dwindle"));json_object_put(a);
 a=json_tokener_parse("{\"id\":6,\"tiledLayout\":\"unknown\"}");read_wm_layout(a);assert(!*ipc_wm_layout());json_object_put(a);
 a=json_tokener_parse("[{\"address\":\"0x2a\",\"mapped\":true},{\"address\":\"0x2b\",\"mapped\":true}]");read_tasks(a,"0x2a");assert(mark_urgent("2b")&&ipc_task_urgent(1));assert(!mark_urgent("2a")&&!mark_urgent("bad!"));
 read_tasks(a,"0x2a");assert(ipc_task_urgent(1));read_tasks(a,"0x2b");assert(!ipc_task_urgent(1));json_object_put(a);
 assert(hypr_refresh_flags("custom>>sangui-layout")==8);
 assert(hypr_refresh_flags("custom>>sangui-layout-invalid")==0);
 assert(hypr_refresh_flags("workspacev2>>4,4")==3);
 assert(hypr_refresh_flags("activelayout>>keyboard,English (US)")==4);
 assert(hypr_refresh_flags("configreloaded>>")==7);
 assert(layout_poll_due(3000,0,false)&&!layout_poll_due(2999,0,false)&&!layout_poll_due(6000,0,true));
 {
  /* Workspace IDs are stable; idx is the current position within each output. */
  assert(niri_event("{\"WorkspacesChanged\":{\"workspaces\":["
   "{\"id\":12,\"idx\":1,\"output\":\"eDP-1\",\"is_active\":true,\"is_focused\":true},"
   "{\"id\":20,\"idx\":1,\"output\":\"DP-2\",\"is_active\":true,\"is_focused\":false},"
   "{\"id\":8,\"idx\":2,\"output\":\"eDP-1\",\"is_active\":false,\"is_focused\":false}]}}"));
  assert(count==3&&workspaces[0].id==20&&workspaces[1].id==12&&workspaces[2].id==8);
  assert(!strcmp(workspaces[1].label,"1")&&!strcmp(workspaces[2].label,"2")&&workspaces[1].active);
  assert(niri_event("{\"WorkspacesChanged\":{\"workspaces\":["
   "{\"id\":12,\"idx\":2,\"output\":\"eDP-1\",\"is_active\":true,\"is_focused\":true},"
   "{\"id\":8,\"idx\":1,\"output\":\"eDP-1\",\"is_active\":false,\"is_focused\":false},"
   "{\"id\":20,\"idx\":1,\"output\":\"DP-2\",\"is_active\":true,\"is_focused\":false}]}}"));
  assert(workspaces[0].id==20&&workspaces[1].id==8&&workspaces[2].id==12);
  assert(!strcmp(workspaces[1].label,"1")&&!strcmp(workspaces[2].label,"2")&&workspaces[2].active);
  assert(niri_event("{\"WorkspacesChanged\":{\"workspaces\":[{\"id\":12,\"idx\":1,\"output\":null},{\"id\":8,\"idx\":2,\"output\":null}]}}"));
  assert(count==2&&workspaces[0].id==12&&workspaces[1].id==8);
  struct json_object*a=json_tokener_parse("[{\"id\":4,\"monitor\":\"DP-2\"},{\"id\":2,\"monitor\":\"eDP-1\"}]");
  read_ws(a,4,false);assert(count==2&&workspaces[0].id==2&&workspaces[1].id==4&&workspaces[1].active);json_object_put(a);
  ipc_close();
 }
 puts("PASS: Niri events and Hyprland workspace/task snapshot parser");
}
