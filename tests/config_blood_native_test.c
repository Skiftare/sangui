#define _GNU_SOURCE
#include "../native/config.h"
#include <assert.h>
#include <glib/gstdio.h>
#include <stdint.h>
#include <string.h>

int main(void){
 char *root=g_dir_make_tmp("sangui-config-policy-XXXXXX",NULL);assert(root);g_setenv("XDG_CONFIG_HOME",root,TRUE);
 char *dir=g_build_filename(root,"sangui",NULL),*path=g_build_filename(dir,"config.ini",NULL);
 assert(g_mkdir(dir,0700)==0);
 const char *valid="SANGUI-WIDGETS\t1\t4\t1\nI\t1\tclock\t2\t32\t12\t3\t0\t5\nI\t2\tcontrols\t2\t0\t0\t2\t0\t0\nI\t3\tplugin:example\t0\t0\t0\t2\t0\t0\nU\t1\tclock\t0\t32\t12\t3\t0\t1\n";
 GKeyFile *key=g_key_file_new();g_key_file_set_string(key,"panel","instances-v1",valid);
 g_key_file_set_string(key,"appearance","theme","Tundra");g_key_file_set_string(key,"animations","start-style","fade");g_key_file_set_integer(key,"animations","start-duration",59);
 assert(g_key_file_save_to_file(key,path,NULL));cfg_load();
 assert(cfg_nmodules()==3&&cfg_module(0)==M_CLOCK&&cfg_module(1)==M_CONTROLS&&cfg_module(2)==0);
 assert(cfg_instance(0)==10001&&cfg_zone(10001)==2&&cfg_instance_option(10001)==5&&cfg_panel_undo_available());
 assert(cfg_color(C_ACCENT)==0x90d9c0&&cfg_color(C_HOVER)==0x374851&&cfg_color(C_ON_ACCENT)==0x171820);
 assert(cfg_animation_style(MOTION_START)==2&&cfg_animation_ms(MOTION_START)==110&&!strcmp(cfg_animation_style_label(MOTION_START,2),"Fade"));
 assert(cfg_save()==0&&g_key_file_load_from_file(key,path,G_KEY_FILE_NONE,NULL));
 char *same=g_key_file_get_string(key,"panel","instances-v1",NULL);assert(!strcmp(same,valid));g_free(same);
 assert(cfg_set_instance_option(10001,6)==-1&&cfg_instance_option(10001)==5&&cfg_panel_undo_available());
 assert(g_remove(path)==0&&g_mkdir(path,0700)==0);
 assert(cfg_set_instance_option(10001,4)==-1&&cfg_instance_option(10001)==5&&cfg_panel_undo_available());
 assert(g_rmdir(path)==0&&cfg_save()==0);
 assert(cfg_panel_undo()==0&&cfg_nmodules()==1&&cfg_zone(10001)==0&&cfg_instance_option(10001)==1);
 cfg_close();
 const char *broken="SANGUI-WIDGETS\t1\t2\t0\nI\t1\twifi\t2\t32\t12\t3\t0\t0\n";
 g_key_file_set_string(key,"panel","instances-v1",broken);g_key_file_set_string(key,"panel","modules","clock;");
 assert(g_key_file_save_to_file(key,path,NULL));cfg_load();assert(cfg_nmodules()==1&&cfg_module(0)==M_CLOCK);
 assert(cfg_set_instance_option(cfg_instance(0),2)==-1&&!cfg_panel_undo_available());assert(cfg_save()==0);
 assert(g_key_file_load_from_file(key,path,G_KEY_FILE_NONE,NULL));same=g_key_file_get_string(key,"panel","instances-v1",NULL);assert(!strcmp(same,broken));g_free(same);
 assert(cfg_valid_desktop_id("Работа.desktop")&&!cfg_valid_desktop_id("../../app.desktop")&&!cfg_valid_desktop_id("a.desktop;"));
 assert(!cfg_runner_provider_enabled("chatgpt")&&cfg_set_runner_provider_enabled("chatgpt",1)==-1);
 const char *outputs[]={"DP-1","all","-1","DP-1","eDP.2","eDP/3"};assert(cfg_video_outputs(outputs,6)==1&&cfg_video_output_count()==2&&!strcmp(cfg_video_output_name(1),"eDP.2"));
 char *image=g_build_filename(root,"header.png",NULL);
 unsigned char png[33]={137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,40,0,0,0,20,8,2,0,0,0,0,0,0,0};
 assert(g_file_set_contents(image,(const char*)png,sizeof png,NULL)&&cfg_set_profile_avatar(image)==0&&cfg_set_background_path(image)==0);
 png[16]=1;assert(g_file_set_contents(image,(const char*)png,sizeof png,NULL)&&cfg_set_profile_avatar(image)==-1&&cfg_set_background_path(image)==-1);
 cfg_close();g_key_file_unref(key);g_remove(image);g_remove(path);g_rmdir(dir);g_rmdir(root);g_free(image);g_free(path);g_free(dir);g_free(root);
 g_print("PASS: native config widget schema, exact persistence, malformed recovery, palettes, animation, names and image bounds\n");
}
