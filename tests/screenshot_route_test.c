#include "../native/screenshot.h"
#include <assert.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
int main(int argc,char**argv){
 if(argc==3&&!strcmp(argv[1],"--frozen-capture")){
   assert(!strcmp(argv[2],"region"));
   struct stat st;assert(fstat(3,&st)==0&&S_ISREG(st.st_mode)&&!(st.st_mode&0077)&&st.st_nlink==0);
   unsigned char bytes[8];assert(read(3,bytes,sizeof bytes)==8&&!memcmp(bytes,"\211PNG\r\n\032\n",8));
   assert(g_file_set_contents(g_getenv("SANGUI_CAPTURE_MARKER"),"ok",2,NULL));return 0;
 }
 char*tmp=g_dir_make_tmp("sangui-capture-test-XXXXXX",NULL);assert(tmp);
 char*grim=g_build_filename(tmp,"grim",NULL),*marker=g_build_filename(tmp,"marker",NULL);
 assert(g_file_set_contents(grim,"#!/bin/sh\n[ \"$1\" = '-t' ] && [ \"$2\" = png ] && [ \"$#\" = 3 ] || exit 3\nprintf '\\211PNG\\015\\012\\032\\012' > \"$3\"\n",-1,NULL));
 assert(g_chmod(grim,0700)==0);g_setenv("PATH",tmp,TRUE);g_setenv("SANGUI_CAPTURE_MARKER",marker,TRUE);
 assert(screenshot_spawn_frozen(1,false)==0);
 for(int i=0;i<100&&!g_file_test(marker,G_FILE_TEST_EXISTS);i++){while(g_main_context_iteration(NULL,FALSE)){}g_usleep(20000);}
 assert(g_file_test(marker,G_FILE_TEST_EXISTS));g_remove(marker);
 assert(g_file_set_contents(grim,"#!/bin/sh\n[ \"$1\" = '-t' ] && [ \"$2\" = png ] && [ \"$3\" = '-c' ] && [ \"$#\" = 4 ] || exit 3\nprintf '\\211PNG\\015\\012\\032\\012' > \"$4\"\n",-1,NULL));
 assert(g_chmod(grim,0700)==0&&screenshot_spawn_frozen(1,true)==0);
 for(int i=0;i<100&&!g_file_test(marker,G_FILE_TEST_EXISTS);i++){while(g_main_context_iteration(NULL,FALSE)){}g_usleep(20000);}
 assert(g_file_test(marker,G_FILE_TEST_EXISTS));g_remove(marker);g_remove(grim);g_rmdir(tmp);g_free(marker);g_free(grim);g_free(tmp);
 g_print("PASS: frozen screenshot captured before editor, exact full-screen argv and anonymous owner-only fd transfer\n");
}
