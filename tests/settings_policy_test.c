#include "../native/settings_controls.h"
#include "../native/settings_policy_abi.h"
#include "../native/config.h"
#include <assert.h>
#include <glib/gstdio.h>
#include <string.h>
int main(void){
 static const struct {int code,count;const char*first,*last;} cases[]={
 {SET_DOCK,3,"Left","Right"},{SET_WIDGET_ZONE,3,"Left","Right"},{SET_WIDGET_ALIGN,3,"Left","Right"},
 {SET_RUNNER,3,"Center","Top"},{SET_PRESET,2,"Soft","Opaque"},{SET_LOCK_ALIGN,3,"Center","Right"},
 {SET_LOCK_BACKGROUND,2,"Wallpaper","Solid"},{SET_COLOR_SOURCE,2,"Theme","Wallpaper"},
 {SET_CAPTURE_BEHAVIOR,2,"Editor","Direct save"},{SET_LOCK_KEYBOARD,2,"English if available","Last used"},
 {SET_CLOCK_DATE_FORMAT,3,"27 Dec","12/27"},{SET_WIDGET_CLOCK,6,"HH:MM","HH:MM + MM/DD"},
 {SET_WIDGET_LANGUAGE,3,"Full name","Flag"},{SET_WIDGET_METRIC,2,"Label and value","Value only"},
 {SET_WIDGET_MEDIA,4,"Title","Status only"},{SET_FILE_CHOOSER,2,"System file dialog","Sangui file picker"},
 {SET_START_ROWS,2,"3 rows","4 rows"}
 };
 for(unsigned i=0;i<sizeof cases/sizeof *cases;i++){
    uint8_t out[64]={0};int code=cases[i].code,n=cases[i].count;
    assert(sangui_shm_settings_policy_options(code)==n);
    assert(sangui_shm_settings_policy_label(code,0,out,sizeof out)==(int)strlen(cases[i].first));
    assert(!strcmp((char*)out,cases[i].first));
    assert(sangui_shm_settings_policy_label(code,n-1,out,sizeof out)==(int)strlen(cases[i].last));
    assert(!strcmp((char*)out,cases[i].last));
    assert(sangui_shm_settings_policy_label(code,n,out,sizeof out)==0&&!out[0]);
    assert(sangui_shm_settings_policy_label(code,-1,out,sizeof out)==0&&!out[0]);
    out[0]=42;assert(sangui_shm_settings_policy_label(code,0,out,1)<0&&out[0]==42);
 }
 assert(!sangui_shm_settings_policy_options(SET_BG)&&!sangui_shm_settings_policy_options(SET_VIDEO_OUTPUT));
 assert(sangui_shm_settings_policy_step(SET_DELAY,350,1)==400);
 assert(sangui_shm_settings_policy_step(SET_MOTION_MS_BASE,60,-1)==60);
 assert(sangui_shm_settings_policy_step(SET_MOTION_MS_BASE+8,300,1)==300);
 assert(sangui_shm_settings_policy_step(SET_WIDGET_WIDTH,32,-1)==0);
 assert(sangui_shm_settings_policy_step(SET_LOCK_DURATION,140,1)==145);
 assert(sangui_shm_settings_policy_unit(SET_LOCK_DIM)==2);
 assert(sangui_shm_settings_policy_unit(SET_WIDGET_MIN)==3);
 assert(sangui_shm_settings_policy_unit(SET_DELAY)==1);
 assert(sangui_shm_settings_policy_unit(SET_START_ROWS)==0);
 /* Actual configuration adapter: no change to default provider or dynamic
    choices. Persisted setters retain their baseline validation. */
 char*dir=g_dir_make_tmp("sangui-settings-policy-XXXXXX",NULL);assert(dir);g_setenv("XDG_CONFIG_HOME",dir,TRUE);cfg_load();
 assert(cfg_file_picker_provider()==0&&setting_value(SET_FILE_CHOOSER,0)==0);
 for(unsigned i=0;i<sizeof cases/sizeof *cases;i++){
    assert(setting_options(cases[i].code)==cases[i].count);
    char*l=setting_option_label(cases[i].code,0);assert(!strcmp(l,cases[i].first));g_free(l);
    l=setting_option_label(cases[i].code,cases[i].count-1);assert(!strcmp(l,cases[i].last));g_free(l);
 }
 const char*outputs[]={"eDP-1","DP-2"};cfg_video_outputs(outputs,2);
 assert(setting_options(SET_PANEL_PRIMARY)==3&&setting_options(SET_VIDEO_OUTPUT)==2);
 char*l=setting_option_label(SET_PANEL_PRIMARY,0);assert(!strcmp(l,"Automatic"));g_free(l);
 l=setting_option_label(SET_PANEL_PRIMARY,2);assert(!strcmp(l,"DP-2"));g_free(l);
 assert(setting_options(SET_MOTION_STYLE_BASE)==3&&setting_options(SET_MOTION_STYLE_BASE+1)==2);
 l=setting_option_label(SET_MOTION_STYLE_BASE,2);assert(!strcmp(l,"Fade"));g_free(l);
 assert(!strcmp(setting_unit(SET_LOCK_DIM),"%")&&!strcmp(setting_unit(SET_WIDGET_MIN),"px"));
 assert(setting_step(SET_MOTION_MS_BASE,300,1)==300&&setting_step(SET_WIDGET_WIDTH,32,-1)==0);
 assert(setting_write(SET_MOTION_MS_BASE,0,500,1)==0&&setting_value(SET_MOTION_MS_BASE,0)==300);
 assert(setting_write(SET_FILE_CHOOSER,0,2,1)==-1&&cfg_file_picker_provider()==0);
 assert(setting_write(SET_FILE_CHOOSER,0,1,1)==0&&cfg_file_picker_provider()==1);
 cfg_close();cfg_load();assert(cfg_file_picker_provider()==1);
 assert(setting_write(SET_FILE_CHOOSER,0,0,1)==0);cfg_close();g_free(dir);
 return 0;
}
