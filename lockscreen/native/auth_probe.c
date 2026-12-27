#define _GNU_SOURCE
#include "auth.h"
#include <errno.h>
#include <fcntl.h>
#include <glib.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <string.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>

// Probe return codes: 0 accepted, 1 rejected, 2 unavailable, 3 no TTY,
// 4 cancelled/invalid input, 5 worker/terminal failure. No Wayland API here.
static volatile sig_atomic_t interrupted;
static void stop_input(int signum){(void)signum;interrupted=1;}
static int set_terminal(int fd,const struct termios*t){int rc;do{rc=tcsetattr(fd,TCSAFLUSH,t);}while(rc<0&&errno==EINTR);return rc;}
static bool valid_secret(struct lock_secret*s,ssize_t n){
    if(n<=1||n>=LOCK_SECRET_CAP||s->bytes[n-1]!='\n')return false;
    s->bytes[n-1]=0;s->len=(size_t)n-1;
    if(!g_utf8_validate(s->bytes,(gssize)s->len,NULL))return false;
    for(const char*p=s->bytes;*p;p=g_utf8_next_char(p))if(g_unichar_iscntrl(g_utf8_get_char(p)))return false;
    return true;
}
static int read_hidden(int fd,struct lock_secret*s){
    struct termios old,hidden;if(tcgetattr(fd,&old)<0)return 5;hidden=old;
    hidden.c_lflag|=ICANON|ISIG;
    hidden.c_lflag&=~(ECHO|ECHONL|ECHOE|ECHOK|ECHOCTL|ECHOKE);
    const int signals[]={SIGINT,SIGTERM,SIGHUP,SIGQUIT,SIGTSTP};
    struct sigaction previous[sizeof signals/sizeof signals[0]],handler={0};
    handler.sa_handler=stop_input;sigemptyset(&handler.sa_mask);interrupted=0;
    size_t installed=0;int result=5;
    for(;installed<sizeof signals/sizeof signals[0];installed++)if(sigaction(signals[installed],&handler,&previous[installed])<0)break;
    if(installed==sizeof signals/sizeof signals[0]&&!interrupted&&set_terminal(fd,&hidden)==0){
        static const char prompt[]="Password (hidden, one attempt): ";
        ssize_t n=-1;
        if(write(fd,prompt,sizeof prompt-1)==(ssize_t)sizeof prompt-1&&!interrupted)n=read(fd,s->bytes,sizeof s->bytes-1);
        // Restore echo before doing any PAM operations or reporting a result.
        int restored=set_terminal(fd,&old);(void)write(fd,"\n",1);
        if(restored<0)result=5;
        else if(interrupted||!valid_secret(s,n))result=4;
        else result=0;
    }
    while(installed){installed--;sigaction(signals[installed],&previous[installed],NULL);}
    return result;
}
int pulse_lock_auth_probe(void){
    // Never consume stdin/pipes, never prompt in a background process.
    int tty=open("/dev/tty",O_RDWR|O_CLOEXEC|O_NOCTTY);
    if(tty<0)return 3;
    if(tcgetpgrp(tty)!=getpgrp()){close(tty);return 3;}
    struct lock_secret secret={0};struct lock_auth auth={.tx=-1,.rx=-1,.pid=-1};
    int result=2;
    if(mlock(&secret,sizeof secret)<0){close(tty);return result;}
    if(lock_auth_start(&auth)==0){
        result=read_hidden(tty,&secret);
        if(result==0){
            if(lock_auth_send(&auth,&secret)<0)result=5;
            else {
                // One submitted attempt, no retry. Leave Ctrl-C available after echo restoration.
                struct pollfd f={.fd=auth.rx,.events=POLLIN};
                int n=poll(&f,1,120000);
                int reply=n>0?lock_auth_result(&auth):-1;
                result=reply==2?0:reply==1?1:5;
            }
        }
        lock_auth_close(&auth);
    }
    lock_secret_clear(&secret);munlock(&secret,sizeof secret);close(tty);return result;
}
