#define _GNU_SOURCE
#include "../native/update_helper.c"
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <assert.h>

int main(void){
 const char*script="import sys\nraise SystemExit(0 if sys.argv[1:] == ['check', '--tag', 'v0.0.1'] else 2)\n";
 char*dir=g_dir_make_tmp("sangui-inert-helper-XXXXXX",NULL);assert(dir);
 char*path=g_build_filename(dir,"helper.py",NULL);assert(g_file_set_contents(path,script,-1,NULL));assert(!chmod(path,0600));
 char*hash=g_compute_checksum_for_string(G_CHECKSUM_SHA256,script,-1);
 assert(update_helper_fd(path,"")==-1);
 int fd=update_helper_fd(path,hash);assert(fd>=0);
 assert(fcntl(fd,F_GET_SEALS)&F_SEAL_WRITE);
 assert(g_file_set_contents(path,"not the trusted script",-1,NULL));assert(update_helper_fd(path,hash)==-1);
 char*sym=g_build_filename(dir,"symlink.py",NULL);assert(!symlink(path,sym));assert(update_helper_fd(sym,hash)==-1);
 if(!access("/usr/bin/python3",X_OK)){
  GSubprocessLauncher*l=g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_SILENCE|G_SUBPROCESS_FLAGS_STDERR_SILENCE);
  g_subprocess_launcher_take_fd(l,fd,3);
  const char*argv[]={"/usr/bin/python3","-I","/proc/self/fd/3","check","--tag","v0.0.1",NULL};
  GSubprocess*p=g_subprocess_launcher_spawnv(l,argv,NULL);assert(p);assert(g_subprocess_wait_check(p,NULL,NULL));g_object_unref(p);g_object_unref(l);
 }else close(fd);
 g_remove(sym);g_remove(path);g_rmdir(dir);g_free(sym);g_free(path);g_free(dir);g_free(hash);
 puts("PASS: verified, sealed inert helper remains unchanged even after source replacement; unverified and symlink copies rejected");
}
