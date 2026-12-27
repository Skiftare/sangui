/* Linux x86_64 process/fd boundary. No JSON, permissions, or UI policy here. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <linux/close_range.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_ARTIFACT (16u * 1024u * 1024u)
#define MAX_REQUEST 4096u
#define MAX_RESPONSE 16384u
#ifndef SANGUI_BWRAP_PATH
#define SANGUI_BWRAP_PATH "/usr/bin/bwrap"
#endif

static void close_fd(int *fd) { if (*fd >= 0) close(*fd); *fd = -1; }
static bool write_all(int fd, const uint8_t *bytes, size_t len) {
    while (len) {
        ssize_t n=write(fd,bytes,len);
        if(n<0&&errno==EINTR) continue;
        if(n<=0) return false;
        bytes+=n; len-=(size_t)n;
    }
    return true;
}
static int sealed_memfd(const char *name,const uint8_t *bytes,size_t n,mode_t mode) {
    int fd=memfd_create(name,MFD_CLOEXEC|MFD_ALLOW_SEALING);
    if(fd<0) return -1;
    if(!write_all(fd,bytes,n)||fchmod(fd,mode)||
       fcntl(fd,F_ADD_SEALS,F_SEAL_WRITE|F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL)<0||
       lseek(fd,0,SEEK_SET)<0) {close(fd);return -1;}
    return fd;
}

#if defined(__x86_64__) && !defined(__ILP32__)
#define ALLOW_NR(name) BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K,__NR_##name,0,1), BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_ALLOW)
static int filter_fd(void) {
    /* Kernel-native BPF, not a libseccomp dynamic dependency. Reject other ABIs.
     * execve is required for bwrap's initial handoff; no other executables
     * except the sealed plugin and trusted loader/libc exist in its mount tree. */
    const struct sock_filter rules[]={
        BPF_STMT(BPF_LD|BPF_W|BPF_ABS,offsetof(struct seccomp_data,arch)),
        BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K,AUDIT_ARCH_X86_64,1,0),
        BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_KILL_PROCESS),
        BPF_STMT(BPF_LD|BPF_W|BPF_ABS,offsetof(struct seccomp_data,nr)),
        ALLOW_NR(read),ALLOW_NR(write),ALLOW_NR(readv),ALLOW_NR(writev),ALLOW_NR(close),
        ALLOW_NR(fstat),ALLOW_NR(newfstatat),ALLOW_NR(stat),ALLOW_NR(lstat),ALLOW_NR(statx),
        ALLOW_NR(mmap),ALLOW_NR(mprotect),ALLOW_NR(munmap),ALLOW_NR(mremap),ALLOW_NR(brk),ALLOW_NR(madvise),
        ALLOW_NR(arch_prctl),ALLOW_NR(set_tid_address),ALLOW_NR(set_robust_list),ALLOW_NR(rseq),
        ALLOW_NR(rt_sigaction),ALLOW_NR(rt_sigprocmask),ALLOW_NR(rt_sigreturn),ALLOW_NR(sigaltstack),
        ALLOW_NR(getrandom),ALLOW_NR(getpid),ALLOW_NR(gettid),ALLOW_NR(getuid),ALLOW_NR(geteuid),
        ALLOW_NR(getgid),ALLOW_NR(getegid),ALLOW_NR(clock_gettime),ALLOW_NR(clock_nanosleep),
        ALLOW_NR(nanosleep),ALLOW_NR(gettimeofday),ALLOW_NR(futex),ALLOW_NR(sched_yield),
        ALLOW_NR(sched_getaffinity),ALLOW_NR(prlimit64),ALLOW_NR(getrlimit),ALLOW_NR(ioctl),
        ALLOW_NR(fcntl),ALLOW_NR(lseek),ALLOW_NR(openat),ALLOW_NR(access),ALLOW_NR(faccessat),
#ifdef __NR_faccessat2
        ALLOW_NR(faccessat2),
#endif
        ALLOW_NR(readlink),ALLOW_NR(readlinkat),ALLOW_NR(getcwd),ALLOW_NR(getdents64),ALLOW_NR(uname),
        ALLOW_NR(exit),ALLOW_NR(exit_group),ALLOW_NR(execve),ALLOW_NR(poll),ALLOW_NR(ppoll),
        ALLOW_NR(select),ALLOW_NR(pselect6),
        BPF_STMT(BPF_RET|BPF_K,SECCOMP_RET_ERRNO|EPERM)
    };
    return sealed_memfd("sangui-seccomp",(const uint8_t *)rules,sizeof rules,0400);
}
#undef ALLOW_NR
#else
static int filter_fd(void) { errno=ENOTSUP;return -1; }
#endif

static bool limit(int what,rlim_t value) {
    struct rlimit lim={value,value};return setrlimit(what,&lim)==0;
}
static int64_t now_ms(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void kill_reap(pid_t pid) {
    if(pid<=0)return;
    (void)kill(-pid,SIGKILL);(void)kill(pid,SIGKILL);
    while(waitpid(pid,NULL,0)<0&&errno==EINTR){}
}

/* Called only with fixed trusted launcher argv by public ABI. Test transport
 * fixtures exercise this private function without changing production argv. */
static int bounded_exec(char *const argv[],const uint8_t *request,size_t req_len,
                        uint8_t *out,size_t cap,int snap,int sec) {
    if(!req_len||req_len>MAX_REQUEST||cap<MAX_RESPONSE)return -1;
    for(int fd=0;fd<3;fd++)if(fcntl(fd,F_GETFD)<0)return -1;
    int input[2]={-1,-1},output[2]={-1,-1},null=-1,result=-1;
    pid_t pid=-1,parent=getpid();
    size_t used=0;bool eof=false;
    int64_t started=now_ms();if(started<0)return -1;
    if(pipe2(input,O_CLOEXEC)||pipe2(output,O_CLOEXEC))goto done;
    // Prefill at most PIPE_BUF while both pipe ends remain open. No SIGPIPE or
    // unbounded write against a hostile child.
    if(!write_all(input[1],request,req_len))goto done;
    close_fd(&input[1]);
    null=open("/dev/null",O_WRONLY|O_CLOEXEC);
    if(null<0)goto done;
    pid=fork();
    if(pid==0) {
        if(prctl(PR_SET_PDEATHSIG,SIGKILL)||getppid()!=parent||setsid()<0||
           dup2(input[0],STDIN_FILENO)<0||dup2(output[1],STDOUT_FILENO)<0||
           dup2(null,STDERR_FILENO)<0||chdir("/")||
           !limit(RLIMIT_CORE,0)||!limit(RLIMIT_CPU,1)||
           !limit(RLIMIT_AS,128u*1024u*1024u)||!limit(RLIMIT_FSIZE,1024u*1024u)||
           !limit(RLIMIT_NOFILE,32))_exit(126);
        (void)signal(SIGPIPE,SIG_DFL);
        // Fail closed on old kernels rather than accidentally leak FDs.
        if(syscall(SYS_close_range,3u,~0u,CLOSE_RANGE_CLOEXEC)<0)_exit(126);
        if(snap>=0&&fcntl(snap,F_SETFD,0)<0)_exit(126);
        if(sec>=0&&fcntl(sec,F_SETFD,0)<0)_exit(126);
        char *const env[]={NULL};
        execve(argv[0],argv,env);
        _exit(126);
    }
    if(pid<0)goto done;
    close_fd(&input[0]);close_fd(&output[1]);close_fd(&null);
    if(fcntl(output[0],F_SETFL,O_NONBLOCK)<0)goto done;
    while(!eof) {
        int64_t time=now_ms();if(time<0||time-started>=1000)goto done;
        struct pollfd p={output[0],POLLIN|POLLHUP,0};
        int r=poll(&p,1,(int)(1000-(time-started)));
        if(r<0&&errno==EINTR)continue;
        if(r<=0)goto done;
        uint8_t extra;
        ssize_t n=read(output[0],used<MAX_RESPONSE?out+used:&extra,used<MAX_RESPONSE?MAX_RESPONSE-used:1);
        if(n<0&&(errno==EINTR||errno==EAGAIN))continue;
        if(n<0||(n>0&&used==MAX_RESPONSE))goto done;
        if(!n)eof=true;else used+=(size_t)n;
    }
    for(;;) {
        int status;pid_t r=waitpid(pid,&status,WNOHANG);
        if(r==pid){pid=-1;if(WIFEXITED(status)&&WEXITSTATUS(status)==0)result=(int)used;break;}
        if(r<0&&errno!=EINTR){if(errno==ECHILD)pid=-1;goto done;}
        int64_t time=now_ms();if(time<0||time-started>=1000)goto done;
        (void)poll(NULL,0,5);
    }
done:
    if(pid>0)kill_reap(pid);
    close_fd(&input[0]);close_fd(&input[1]);close_fd(&output[0]);close_fd(&output[1]);close_fd(&null);
    return result;
}

static bool trusted_system_file(const char *p) {
    struct stat s;
    return !stat(p,&s)&&S_ISREG(s.st_mode)&&s.st_uid==0&&!(s.st_mode&(S_IWGRP|S_IWOTH|S_ISUID|S_ISGID));
}

int32_t sangui_plugin_run(const uint8_t *artifact,uint64_t len,const uint8_t *req,uint64_t req_len,
                          uint8_t *out,uint64_t cap) {
    if(geteuid()==0||!artifact||len<4||len>MAX_ARTIFACT||memcmp(artifact,"\177ELF",4)||
       !req||!out||req_len<1||req_len>MAX_REQUEST||cap<MAX_RESPONSE||
       !trusted_system_file(SANGUI_BWRAP_PATH)||access(SANGUI_BWRAP_PATH,X_OK))return -1;
    const char *lib="/usr/lib/libc.so.6",*loader="/usr/lib/ld-linux-x86-64.so.2";
    if(!trusted_system_file(lib)||!trusted_system_file(loader)){
        lib="/lib/x86_64-linux-gnu/libc.so.6";loader="/lib64/ld-linux-x86-64.so.2";
        if(!trusted_system_file(lib)||!trusted_system_file(loader))return -1;
    }
    int snap=sealed_memfd("sangui-plugin",artifact,(size_t)len,0500),sec=filter_fd(),r=-1;
    if(snap<0||sec<0)goto done;
    char snap_name[16],sec_name[16];
    if(snprintf(snap_name,sizeof snap_name,"%d",snap)<0||snprintf(sec_name,sizeof sec_name,"%d",sec)<0)goto done;
    char *const argv[]={
        SANGUI_BWRAP_PATH,"--unshare-user","--unshare-net","--unshare-pid","--unshare-ipc",
        "--unshare-uts","--unshare-cgroup","--disable-userns","--die-with-parent","--cap-drop","ALL",
        "--clearenv","--setenv","LANG","C","--size","1048576","--tmpfs","/tmp","--chdir","/tmp",
        "--ro-bind",(char*)lib,"/lib/libc.so.6","--ro-bind",(char*)lib,"/usr/lib/libc.so.6",
        "--ro-bind",(char*)lib,"/lib/x86_64-linux-gnu/libc.so.6","--ro-bind",(char*)loader,
        "/lib64/ld-linux-x86-64.so.2","--ro-bind-fd",snap_name,"/plugin","--remount-ro","/",
        "--seccomp",sec_name,"--","/plugin",NULL
    };
    r=bounded_exec(argv,req,(size_t)req_len,out,(size_t)cap,snap,sec);
done:
    close_fd(&snap);close_fd(&sec);
    return r;
}

/* Source is the host's explicitly selected installation path, never a path
 * obtained from a plugin response. Refuse symlinks, FIFOs, and partial reads. */
int32_t sangui_plugin_read(const uint8_t *path,uint64_t n,uint8_t *out,uint64_t cap) {
    if(!path||!out||!n||n>=PATH_MAX||path[0]!='/'||memchr(path,0,(size_t)n)||!cap||cap>MAX_ARTIFACT)return -1;
    char p[PATH_MAX];memcpy(p,path,(size_t)n);p[n]=0;
    int fd=open(p,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return -1;
    struct stat st;int result=-1;size_t used=0;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<0||(uint64_t)st.st_size>cap)goto done;
    while(used<cap) {
        ssize_t r=read(fd,out+used,(size_t)cap-used);
        if(r<0&&errno==EINTR)continue;
        if(r<0)goto done;
        if(!r)break;
        used+=(size_t)r;
    }
    uint8_t extra;ssize_t trailing;
    do {trailing=read(fd,&extra,1);}while(trailing<0&&errno==EINTR);
    if(!trailing&&used==(size_t)st.st_size)result=(int32_t)used;
done: close(fd);return result;
}
