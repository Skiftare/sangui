#define _GNU_SOURCE
#include "auth.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

bool lock_auth_trusted_metadata(mode_t mode,uid_t uid,off_t size){
    return S_ISREG(mode)&&uid==0&&!(mode&(S_IWGRP|S_IWOTH))&&size>0;
}
int lock_auth_check_service(const char*path){
    // O_NONBLOCK prevents an unexpected FIFO from blocking this safety check.
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return errno==ENOENT?LOCK_PAM_MISSING:LOCK_PAM_UNTRUSTED;
    struct stat st;bool trusted=!fstat(fd,&st)&&lock_auth_trusted_metadata(st.st_mode,st.st_uid,st.st_size);
    close(fd);return trusted?LOCK_PAM_READY:LOCK_PAM_UNTRUSTED;
}
int pulse_lock_policy_status(void){return lock_auth_check_service("/etc/pam.d/sangui-lock");}
