#define _GNU_SOURCE
#include "runner_provider.h"
#include <gio/gio.h>
#include <string.h>
static gboolean clean_text(const uint8_t*data,size_t n){
 if(!data||!n||memchr(data,0,n)||!g_utf8_validate((const char*)data,n,NULL))return FALSE;
 for(size_t i=0;i<n;i++)if(data[i]<32||data[i]==127)return FALSE;return TRUE;
}
static gboolean local_command(const char*path){
 const char*name=g_str_has_prefix(path,"/usr/bin/")?path+9:g_str_has_prefix(path,"/bin/")?path+5:NULL;
 if(!name||!*name||strlen(name)>32||strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789_-")!=strlen(name))return FALSE;
 const char*blocked[]={"sh","bash","zsh","fish","dash","ksh","env","sudo","pkexec","busybox",NULL};
 for(int i=0;blocked[i];i++)if(!strcmp(name,blocked[i]))return FALSE;return TRUE;
}
int runner_provider_spawn(const uint8_t*packed,uint64_t n){
 if(!packed||!n||n>17408||packed[n-1]!=0)return -1;
 char**argv=g_new0(char*,17);size_t pos=0;int count=0,rc=-1;
 while(pos<n&&count<16){const uint8_t*end=memchr(packed+pos,0,n-pos);if(!end)goto done;size_t len=end-packed-pos;
   if(len>16384||!clean_text(packed+pos,len))goto done;argv[count++]=g_strndup((const char*)packed+pos,len);pos+=len+1;}
 if(pos!=n||!count)goto done;
 gboolean browser=!strcmp(argv[0],"xdg-open");
 if(browser){if(count!=2||!g_str_has_prefix(argv[1],"https://"))goto done;}
 else if(!local_command(argv[0]))goto done;

 rc=g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH|G_SPAWN_STDOUT_TO_DEV_NULL|G_SPAWN_STDERR_TO_DEV_NULL,NULL,NULL,NULL,NULL)?0:-3;
 done:g_strfreev(argv);return rc;
}
