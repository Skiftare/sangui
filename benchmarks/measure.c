#define _GNU_SOURCE
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
int main(int argc,char**argv){
 if(argc<2)return 2;
 struct timespec a,b;clock_gettime(CLOCK_MONOTONIC,&a);
 pid_t pid=fork();if(pid<0)return 2;
 if(pid==0){
   int fd=open("/dev/null",O_WRONLY);if(fd<0)_exit(126);
   dup2(fd,STDOUT_FILENO);dup2(fd,STDERR_FILENO);close(fd);
   execv(argv[1],argv+1);_exit(127);
 }
 struct rusage r;int status;pid_t got;
 do{got=wait4(pid,&status,0,&r);}while(got<0&&errno==EINTR);
 if(got<0||!WIFEXITED(status)||WEXITSTATUS(status))return 2;
 clock_gettime(CLOCK_MONOTONIC,&b);
 double wall=(b.tv_sec-a.tv_sec)*1000.0+(b.tv_nsec-a.tv_nsec)/1e6;
 double cpu=(r.ru_utime.tv_sec+r.ru_stime.tv_sec)*1000.0+(r.ru_utime.tv_usec+r.ru_stime.tv_usec)/1000.0;
 printf("{\"wall_ms\":%.6f,\"cpu_ms\":%.6f,\"peak_rss_kib\":%ld}\n",wall,cpu,r.ru_maxrss);
}
