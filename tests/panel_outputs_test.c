#include "../native/host.c"
#include <assert.h>
static int streams[4],next_stream;
struct wl_display*__wrap_wl_display_connect(const char*name){
 (void)name;assert(next_stream<4);return wl_display_connect_to_fd(streams[next_stream++]);
}
static void sync_host(struct host*s){assert(wl_display_roundtrip(s->display)>=0);}
static void paint(uint64_t h,int w,int scale){
 struct host*s=host(h);sync_host(s);assert(s->configured&&s->width==w&&s->scale==scale);
 assert(sangui_shm_begin(h)==1);sangui_shm_fill(h,cfg_color(C_BG));assert(sangui_shm_present(h)==0);sync_host(s);
}
int main(int argc,char**argv){
 assert(argc==5);for(int i=0;i<4;i++)streams[i]=atoi(argv[i+1]);cfg_load();
 uint64_t probe=sangui_shm_panel_probe();assert(probe);struct host*p=host(probe);
 assert(session_owner(p)&&!p->surface&&!p->pointer&&!p->keyboard&&p->seat);
 assert(!strcmp(p->outputs[0].connector,"eDP-1")&&!strcmp(p->outputs[1].connector,"DP-2"));
 unsigned akey=sangui_shm_panel_output_key(probe,0),bkey=sangui_shm_panel_output_key(probe,1);
 assert(akey&&bkey&&akey!=bkey);
 sangui_shm_panel_primary_mark(probe,1);sangui_shm_video_sync(probe,0);
 assert(setting_options(SET_PANEL_PRIMARY)==3&&!cfg_panel_all_outputs());
 assert(!setting_write(SET_PANEL_PRIMARY,0,2,1)&&!setting_write(SET_PANEL_ALL,0,1,1));
 char*saved=cfg_panel_primary();assert(!strcmp(saved,"DP-2"));g_free(saved);
 uint64_t a=sangui_shm_panel_open(probe,0,40),b=sangui_shm_panel_open(probe,1,40);
 assert(a&&b&&a!=b&&!session_owner(host(a))&&!session_owner(host(b)));
 assert(clipboard_owner(host(a))==p&&clipboard_owner(host(b))==p);
 assert(!strcmp(surface_connector(host(a)),"eDP-1")&&!strcmp(surface_connector(host(b)),"DP-2"));
 paint(a,1920,1);paint(b,1280,2);
 uint64_t menu=sangui_shm_menu_at(b,60,10,120,160);assert(menu);
 assert(!strcmp(surface_connector(host(menu)),"DP-2"));paint(menu,160,2);
 sangui_shm_close(menu);
 // The compositor removes a monitor, then advertises a fresh global with the same connector.
 sync_host(p);assert(sangui_shm_panel_output_key(probe,0)==akey&&!sangui_shm_panel_output_key(probe,1));
 sangui_shm_video_sync(probe,0);assert(cfg_panel_primary_index()==0&&cfg_panel_all_outputs());
 saved=cfg_panel_primary();assert(!strcmp(saved,"DP-2"));g_free(saved);
 sangui_shm_close(b);assert(panel_surfaces[0]==host(a)&&!panel_surfaces[1]);
 sync_host(p);sync_host(p);assert(sangui_shm_panel_output_key(probe,1)!=bkey&&sangui_shm_panel_output_key(probe,1));
 unsigned fresh=sangui_shm_panel_output_key(probe,1);sangui_shm_video_sync(probe,0);assert(cfg_panel_primary_index()==2);
 sync_host(p);assert(sangui_shm_panel_output_key(probe,1)==fresh&&!strcmp(p->outputs[1].connector,"DP-3"));
 assert(sangui_shm_panel_output_key(probe,0)==akey&&panel_surfaces[0]==host(a));
 sangui_shm_close(a);sangui_shm_close(probe);assert(!panel_probe_host&&!panel_surfaces[0]);
 cfg_close();cfg_load();assert(cfg_panel_all_outputs());saved=cfg_panel_primary();assert(!strcmp(saved,"DP-2"));g_free(saved);cfg_close();
 puts("PASS: one registry/service owner, independent mixed-scale outputs, popup affinity, hotplug identity and persistent primary/all settings");
}
