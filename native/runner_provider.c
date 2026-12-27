#define _GNU_SOURCE
#include "runner_provider.h"
#include <gio/gio.h>
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>

struct copy_wait {GMainLoop*loop;gboolean ok;};
static void copy_done(GObject*object,GAsyncResult*result,gpointer data){
 struct copy_wait*w=data;w->ok=g_subprocess_wait_check_finish(G_SUBPROCESS(object),result,NULL);g_main_loop_quit(w->loop);
}
static gboolean copy_timeout(gpointer data){g_subprocess_force_exit(G_SUBPROCESS(data));return G_SOURCE_REMOVE;}
static int copy_prompt(const uint8_t*text,size_t n){
 int fd=memfd_create("sangui-prompt",MFD_CLOEXEC);if(fd<0)return -1;
 size_t pos=0;while(pos<n){ssize_t w=write(fd,text+pos,n-pos);if(w<0&&errno==EINTR)continue;if(w<=0){close(fd);return -1;}pos+=w;}
 if(lseek(fd,0,SEEK_SET)<0){close(fd);return -1;}
 GSubprocessLauncher*l=g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_SILENCE|G_SUBPROCESS_FLAGS_STDERR_SILENCE);
 g_subprocess_launcher_take_stdin_fd(l,fd);const char*args[]={"wl-copy","--type","text/plain;charset=utf-8",NULL};
 GSubprocess*p=g_subprocess_launcher_spawnv(l,args,NULL);g_object_unref(l);if(!p)return -1;
 GMainContext*ctx=g_main_context_new();g_main_context_push_thread_default(ctx);struct copy_wait w={g_main_loop_new(ctx,FALSE),FALSE};
 GSource*timer=g_timeout_source_new(2000);g_source_set_callback(timer,copy_timeout,p,NULL);g_source_attach(timer,ctx);
 g_subprocess_wait_check_async(p,NULL,copy_done,&w);g_main_loop_run(w.loop);g_source_destroy(timer);g_source_unref(timer);
 g_main_loop_unref(w.loop);g_main_context_pop_thread_default(ctx);g_main_context_unref(ctx);g_object_unref(p);return w.ok?0:-1;
}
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
int runner_provider_spawn(const uint8_t*packed,uint64_t n,const uint8_t*clipboard,uint64_t cn){
 if(!packed||!n||n>17408||packed[n-1]!=0||cn>4096||(cn&&!clean_text(clipboard,cn)))return -1;
 char**argv=g_new0(char*,17);size_t pos=0;int count=0,rc=-1;
 while(pos<n&&count<16){const uint8_t*end=memchr(packed+pos,0,n-pos);if(!end)goto done;size_t len=end-packed-pos;
   if(len>16384||!clean_text(packed+pos,len))goto done;argv[count++]=g_strndup((const char*)packed+pos,len);pos+=len+1;}
 if(pos!=n||!count)goto done;
 gboolean browser=!strcmp(argv[0],"xdg-open");
 if(browser){if(count!=2||!g_str_has_prefix(argv[1],"https://"))goto done;}
 else if(!local_command(argv[0]))goto done;
 if(cn){if(!browser||strcmp(argv[1],"https://chatgpt.com/"))goto done;if(copy_prompt(clipboard,cn)){rc=-2;goto done;}}
 rc=g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH|G_SPAWN_STDOUT_TO_DEV_NULL|G_SPAWN_STDERR_TO_DEV_NULL,NULL,NULL,NULL,NULL)?0:-3;
 done:g_strfreev(argv);return rc;
}
