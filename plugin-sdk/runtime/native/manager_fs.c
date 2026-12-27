#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "manager_probe_bytes.h"
extern int32_t sangui_plugin_run(const uint8_t*,uint64_t,const uint8_t*,uint64_t,uint8_t*,uint64_t);
static int word(const uint8_t *p,uint64_t n,char out[33]){
    if(!n||n>32||p[0]<'a'||p[0]>'z')return 0;
    for(uint64_t i=0;i<n;i++)if(!((p[i]>='a'&&p[i]<='z')||(p[i]>='0'&&p[i]<='9')||p[i]=='_'||p[i]=='-'))return 0;
    memcpy(out,p,n);out[n]=0;return 1;
}
static int private_dir(int fd){
    struct stat s;
    if(fd<0||fstat(fd,&s)||!S_ISDIR(s.st_mode)||s.st_uid!=geteuid()||(s.st_mode&077)){if(fd>=0)close(fd);return -1;}
    return fd;
}
static int root(const uint8_t *p,uint64_t n){
    if(geteuid()==0||!n||n>4095||p[0]!='/'||memchr(p,0,n))return -1;
    char path[4096];memcpy(path,p,n);path[n]=0;
    return private_dir(open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
}
static int raw_subdir(int r,const char *id){return private_dir(openat(r,id,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));}
static int marker(int fd){
    int m=openat(fd,".sangui-managed",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(m<0)return 0;
    struct stat s;char b[4];int ok=!fstat(m,&s)&&S_ISREG(s.st_mode)&&s.st_uid==geteuid()&&s.st_nlink==1&&s.st_size==3&&read(m,b,4)==3&&!memcmp(b,"v1\n",3);
    close(m);return ok;
}
static int subdir(int r,const char *id){int s=raw_subdir(r,id);if(s>=0&&!marker(s)){close(s);return -1;}return s;}
static int read_file(int r,const char *name,uint8_t *out,uint64_t cap){
    int fd=openat(r,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC),res=-1;struct stat st;
    if(fd<0)return -1;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_nlink!=1||(st.st_mode&022)||st.st_size<0||(uint64_t)st.st_size>cap)goto done;
    size_t n=0;while(n<(size_t)st.st_size){ssize_t k=read(fd,out+n,(size_t)st.st_size-n);if(k<0&&errno==EINTR)continue;if(k<=0)goto done;n+=(size_t)k;}
    uint8_t b;if(read(fd,&b,1)==0)res=(int)n;
done: close(fd);return res;
}
static int write_file(int r,const char *name,const uint8_t *p,uint64_t n){
    int fd=openat(r,name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)return -1;
    uint64_t i=0;while(i<n){ssize_t k=write(fd,p+i,n-i);if(k<0&&errno==EINTR)continue;if(k<=0)break;i+=(uint64_t)k;}
    int ok=i==n&&!fsync(fd);close(fd);if(!ok)unlinkat(r,name,0);return ok?0:-1;
}
static const char *names[]={"manifest.json","plugin","sha256","approval.json"};
int32_t sangui_plugin_manager_list(const uint8_t *p,uint64_t n,uint8_t *out,uint64_t cap){
    int fd=root(p,n);if(fd<0)return -1;DIR *dir=fdopendir(fd);if(!dir){close(fd);return -1;}
    uint64_t used=0;struct dirent *e;while((e=readdir(dir))){char id[33];size_t k=strlen(e->d_name);if(!word((uint8_t*)e->d_name,k,id))continue;int s=subdir(fd,id);if(s<0)continue;close(s);if(used+k+1>cap){closedir(dir);return -1;}memcpy(out+used,id,k);used+=k;out[used++]='\n';}
    closedir(dir);return (int32_t)used;
}
int32_t sangui_plugin_manager_read(const uint8_t*p,uint64_t n,const uint8_t*id,uint64_t k,int32_t kind,uint8_t*out,uint64_t cap){
    if(kind<0||kind>3||!cap||cap>16777216)return -1;
    char name[33];if(!word(id,k,name))return -1;int r=root(p,n);if(r<0)return -1;
    int s=subdir(r,name),res=-1;if(s>=0){res=read_file(s,names[kind],out,cap);close(s);}close(r);return res;
}
int32_t sangui_plugin_manager_install(const uint8_t*p,uint64_t n,const uint8_t*id,uint64_t k,const uint8_t*m,uint64_t ml,const uint8_t*b,uint64_t bl,const uint8_t*d,uint64_t dl){
    if(!ml||ml>16384||!bl||bl>16777216||dl!=64)return -1;
    char name[33];if(!word(id,k,name))return -1;int r=root(p,n);if(r<0)return -1;
    if(mkdirat(r,name,0700)){close(r);return -1;}
    int s=raw_subdir(r,name),res=-1;
    if(s>=0){if(!write_file(s,".sangui-managed",(const uint8_t*)"v1\n",3)&&!write_file(s,names[0],m,ml)&&!write_file(s,names[1],b,bl)&&!write_file(s,names[2],d,dl)&&!fsync(s))res=0;
        if(res<0){for(int i=0;i<3;i++)unlinkat(s,names[i],0);unlinkat(s,".sangui-managed",0);}
        close(s);}
    if(res<0)unlinkat(r,name,AT_REMOVEDIR);
    fsync(r);close(r);return res;
}
int32_t sangui_plugin_manager_approval(const uint8_t*p,uint64_t n,const uint8_t*id,uint64_t k,const uint8_t*data,uint64_t size){
    if(size>4096)return -1;
    char name[33];if(!word(id,k,name))return -1;int r=root(p,n);if(r<0)return -1;
    int s=subdir(r,name),res=-1;if(s>=0){if(!size){res=unlinkat(s,names[3],0);if(res&&errno==ENOENT)res=0;}
        else if(!write_file(s,".approval-new",data,size)){res=renameat(s,".approval-new",s,names[3]);if(res)unlinkat(s,".approval-new",0);}
        if(!res&&fsync(s))res=-1;
        close(s);}
    close(r);return res;
}
int32_t sangui_plugin_manager_delete(const uint8_t*p,uint64_t n,const uint8_t*id,uint64_t k){
    char name[33];if(!word(id,k,name))return -1;int r=root(p,n);if(r<0)return -1;
    int s=subdir(r,name);if(s<0){close(r);return -1;}
    // Managed known files only, no recursion. Unknown content is never removed.
    int check=dup(s);DIR *entries=check>=0?fdopendir(check):NULL;if(!entries){if(check>=0)close(check);close(s);close(r);return -1;}
    struct dirent *e;while((e=readdir(entries))){int known=!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")||!strcmp(e->d_name,".sangui-managed");for(int i=0;i<4;i++)known|=!strcmp(e->d_name,names[i]);if(!known){closedir(entries);close(s);close(r);return -1;}}
    closedir(entries);int res=0;for(int i=0;i<4;i++)if(unlinkat(s,names[i],0)&&errno!=ENOENT)res=-1;
    if(!res&&unlinkat(s,".sangui-managed",0))res=-1;
    close(s);if(unlinkat(r,name,AT_REMOVEDIR))res=-1;fsync(r);close(r);return res;
}
int32_t sangui_plugin_manager_probe(void){
    if(geteuid()==0)return 0;
    char path[]="/tmp/sangui-plugin-manager-XXXXXX";int fd=mkstemp(path);if(fd<0)return 0;
    close(fd);char request[128];int n=snprintf(request,sizeof request,"%s\n",path);uint8_t out[16384];
    int result=sangui_plugin_run(probe_bytes,sizeof probe_bytes,(uint8_t*)request,(uint64_t)n,out,sizeof out);
    unlink(path);return result==5&&!memcmp(out,"PASS\n",5);
}
