#define _GNU_SOURCE
#include "../native/auth.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void){
 char tmp[]="/tmp/pulse-policy-XXXXXX";assert(mkdtemp(tmp));
 char path[512],target[512];snprintf(path,sizeof path,"%s/sangui-lock",tmp);snprintf(target,sizeof target,"%s/target",tmp);
 assert(lock_auth_check_service(path)==LOCK_PAM_MISSING);
 assert(symlink(target,path)==0);assert(lock_auth_check_service(path)==LOCK_PAM_UNTRUSTED);assert(unlink(path)==0);
 assert(mkfifo(path,0600)==0);assert(lock_auth_check_service(path)==LOCK_PAM_UNTRUSTED);assert(unlink(path)==0);
 int fd=open(path,O_CREAT|O_EXCL|O_WRONLY,0666);assert(fd>=0);assert(write(fd,"policy",6)==6);assert(fchmod(fd,0666)==0);close(fd);
 assert(lock_auth_check_service(path)==LOCK_PAM_UNTRUSTED);assert(unlink(path)==0);assert(rmdir(tmp)==0);
 assert(lock_auth_trusted_metadata(S_IFREG|0644,0,20));
 assert(!lock_auth_trusted_metadata(S_IFREG|0664,0,20));
 assert(!lock_auth_trusted_metadata(S_IFREG|0644,1000,20));
 assert(!lock_auth_trusted_metadata(S_IFREG|0644,0,0));
 assert(!lock_auth_trusted_metadata(S_IFLNK|0777,0,20));
 puts("PAM policy: absent, symlink, FIFO, writable, untrusted owner and empty refused");
}
