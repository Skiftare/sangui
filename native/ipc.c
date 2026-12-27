#define _GNU_SOURCE
#include "ipc.h"
#include <json-c/json.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/time.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#define MAX_WS 32
static struct ws { long long id; char label[32]; bool active; } workspaces[MAX_WS];
static int count, kind, eventfd=-1;
static char title[256];
static struct {long long id; char title[256];} windows[128];
static int nw;static long long focused;
static char layout[128]="—", hyprpath[108], niri[108], eventbuf[262144];
static size_t used;
static struct json_object *field(struct json_object *o,const char*k){struct json_object*v=NULL;if(o)json_object_object_get_ex(o,k,&v);return v;}
static const char*str(struct json_object*o,const char*k){struct json_object*v=field(o,k);const char*s=v?json_object_get_string(v):NULL;return s?s:"";}
static long long num(struct json_object*o,const char*k){return json_object_get_int64(field(o,k));}
static bool yes(struct json_object*o,const char*k){return json_object_get_boolean(field(o,k));}
static int dial(const char *path){
    struct sockaddr_un a={.sun_family=AF_UNIX};if(!path||strlen(path)>=sizeof a.sun_path)return -1;
    strcpy(a.sun_path,path);int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);if(fd<0)return -1;
    struct timeval t={.tv_sec=0,.tv_usec=250000};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
    if(connect(fd,(struct sockaddr*)&a,sizeof a)<0){close(fd);return -1;}return fd;
}
static struct json_object *request(const char*path,const char*req,bool niri_protocol){
    int fd=dial(path);if(fd<0)return NULL;
    if(send(fd,req,strlen(req),MSG_NOSIGNAL)!=(ssize_t)strlen(req)){close(fd);return NULL;}
    shutdown(fd,SHUT_WR);
    char b[262144];size_t n=0;ssize_t r;
    while(n<sizeof b-1 && (r=read(fd,b+n,sizeof b-1-n))>0){n+=(size_t)r;if(niri_protocol && memchr(b,'\n',n))break;}
    close(fd);b[n]=0;return json_tokener_parse(b);
}
static int cmp(const void*a,const void*b){const struct ws*x=a,*y=b;return (x->id>y->id)-(x->id<y->id);}
static void read_ws(struct json_object*a,long long active,bool is_niri){
    count=0;if(!a||!json_object_is_type(a,json_type_array))return;
    size_t n=json_object_array_length(a);
    for(size_t i=0;i<n && count<MAX_WS;i++){
        struct json_object*w=json_object_array_get_idx(a,i);long long id=num(w,"id");
        if(id<=0)continue;struct ws*s=&workspaces[count++];s->id=id;
        long long idx=is_niri?num(w,"idx"):id;
        snprintf(s->label,sizeof s->label,"%lld",idx);s->active=is_niri?yes(w,"is_focused"):id==active;
    }qsort(workspaces,count,sizeof workspaces[0],cmp);
}
static void hypr_refresh(void){
    struct json_object*win=request(hyprpath,"j/activewindow",false);
    snprintf(title,sizeof title,"%s",str(win,"title"));if(win)json_object_put(win);
    struct json_object*a=request(hyprpath,"j/activeworkspace",false);
    struct json_object*w=request(hyprpath,"j/workspaces",false);
    if(w)read_ws(w,num(a,"id"),false);
    if(a)json_object_put(a);if(w)json_object_put(w);
    struct json_object*d=request(hyprpath,"j/devices",false);
    struct json_object*k=field(d,"keyboards");
    if(k && json_object_is_type(k,json_type_array)){
        for(size_t i=0;i<json_object_array_length(k);i++){
          struct json_object*v=json_object_array_get_idx(k,i);
          if(yes(v,"main")||i==0){const char*l=str(v,"active_keymap");if(l&&*l)snprintf(layout,sizeof layout,"%s",l);if(yes(v,"main"))break;}
        }
    }if(d)json_object_put(d);
}
static struct json_object *layouts;
static void niri_layout(long long idx){
    if(layouts && idx>=0 && (size_t)idx<json_object_array_length(layouts)){
        const char*l=json_object_get_string(json_object_array_get_idx(layouts,(size_t)idx));if(l)snprintf(layout,sizeof layout,"%s",l);
    }
}
static void update_title(void){title[0]=0;for(int i=0;i<nw;i++)if(windows[i].id==focused)snprintf(title,sizeof title,"%s",windows[i].title);}
static void read_window(struct json_object*w){
    long long id=num(w,"id");if(id<=0)return;int i=0;
    while(i<nw&&windows[i].id!=id)i++;if(i==nw){if(nw>=128)return;nw++;}
    windows[i].id=id;snprintf(windows[i].title,sizeof windows[i].title,"%s",str(w,"title"));
    if(yes(w,"is_focused"))focused=id;
}
static bool niri_event(const char*line){
    struct json_object*o=json_tokener_parse(line),*v;
    if(!o)return false;
    bool changed=true;
    if((v=field(o,"WorkspacesChanged")))read_ws(field(v,"workspaces"),0,true);
    else if((v=field(o,"WorkspaceActivated")) && yes(v,"focused")){
        long long id=num(v,"id");for(int i=0;i<count;i++)workspaces[i].active=workspaces[i].id==id;
    }else if((v=field(o,"KeyboardLayoutsChanged"))){
        struct json_object*k=field(v,"keyboard_layouts");if(layouts)json_object_put(layouts);layouts=field(k,"names");if(layouts)json_object_get(layouts);niri_layout(num(k,"current_idx"));
    }else if((v=field(o,"KeyboardLayoutSwitched")))niri_layout(num(v,"idx"));
    else if((v=field(o,"WindowsChanged"))){
        struct json_object*a=field(v,"windows");nw=0;focused=0;
        if(a&&json_object_is_type(a,json_type_array))for(size_t i=0;i<json_object_array_length(a);i++)read_window(json_object_array_get_idx(a,i));
        update_title();
    }else if((v=field(o,"WindowOpenedOrChanged"))){read_window(field(v,"window"));update_title();}
    else if((v=field(o,"WindowFocusChanged"))){focused=num(v,"id");update_title();}
    else if((v=field(o,"WindowClosed"))){long long id=num(v,"id");for(int i=0;i<nw;i++)if(windows[i].id==id){windows[i]=windows[--nw];break;}if(focused==id)focused=0;update_title();}
    else changed=false;
    json_object_put(o);return changed;
}
int ipc_open(void){
    const char*n=getenv("NIRI_SOCKET"),*h=getenv("HYPRLAND_INSTANCE_SIGNATURE"),*r=getenv("XDG_RUNTIME_DIR");
    if(n&&*n&&!(h&&*h)&&strlen(n)<sizeof niri){kind=1;strcpy(niri,n);eventfd=dial(niri);if(eventfd>=0){const char*q="\"EventStream\"\n";if(send(eventfd,q,strlen(q),MSG_NOSIGNAL)<0){close(eventfd);eventfd=-1;}else shutdown(eventfd,SHUT_WR);}}
    else if(h&&*h&&r&&*r&&!(n&&*n)){
        char path[108];int len=snprintf(hyprpath,sizeof hyprpath,"%s/hypr/%s/.socket.sock",r,h);
        if(len<=0||len>=(int)sizeof hyprpath)return -1;
        len=snprintf(path,sizeof path,"%s/hypr/%s/.socket2.sock",r,h);if(len<=0||len>=(int)sizeof path)return -1;
        kind=2;eventfd=dial(path);if(eventfd>=0)hypr_refresh();
    }
    if(eventfd>=0)fcntl(eventfd,F_SETFL,fcntl(eventfd,F_GETFL)|O_NONBLOCK);
    return eventfd;
}
int ipc_fd(void){return eventfd;}
int ipc_events(void){
    if(eventfd<0)return 0;bool changed=false,refresh=false;
    for(int rounds=0;rounds<8;rounds++){
        if(used==sizeof eventbuf-1){used=0;ipc_close();return 1;}
        ssize_t n=read(eventfd,eventbuf+used,sizeof eventbuf-1-used);
        if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))break;
        if(n<=0){ipc_close();return 1;}
        used+=(size_t)n;eventbuf[used]=0;char*start=eventbuf,*end;
        while((end=memchr(start,'\n',used-(size_t)(start-eventbuf)))){
          *end=0;if(kind==1){changed |= niri_event(start);}
          else if(!strncmp(start,"workspace",9)||!strncmp(start,"focusedmon",10)||!strncmp(start,"createworkspace",15)||!strncmp(start,"destroyworkspace",16)||!strncmp(start,"moveworkspace",13)||!strncmp(start,"renameworkspace",15)||!strncmp(start,"activelayout",12)||!strncmp(start,"activewindow",12))refresh=true;
          start=end+1;
        }
        size_t remain=used-(size_t)(start-eventbuf);memmove(eventbuf,start,remain);used=remain;
    }
    if(refresh){hypr_refresh();changed=true;}return changed;
}
void ipc_close(void){if(eventfd>=0)close(eventfd);eventfd=-1;count=0;used=0;nw=0;focused=0;title[0]=0;strcpy(layout,"—");if(layouts)json_object_put(layouts);layouts=NULL;}
int ipc_count(void){return count;}
int ipc_active(int i){return i>=0&&i<count&&workspaces[i].active;}
const char*ipc_label(int i){return i>=0&&i<count?workspaces[i].label:"";}
const char*ipc_layout(void){return layout;}
int ipc_focus(int i){
    if(i<0||i>=count)return -1;char q[180];
    if(kind==1){snprintf(q,sizeof q,"{\"Action\":{\"FocusWorkspace\":{\"reference\":{\"Id\":%lld}}}}\n",workspaces[i].id);struct json_object*r=request(niri,q,true);if(r)json_object_put(r);return r?0:-1;}
    if(kind==2){snprintf(q,sizeof q,"/dispatch workspace %lld",workspaces[i].id);int fd=dial(hyprpath);if(fd<0)return -1;ssize_t n=send(fd,q,strlen(q),MSG_NOSIGNAL);shutdown(fd,SHUT_WR);char b[64];ssize_t got=read(fd,b,sizeof b);close(fd);return n>0&&got>=2&&!memcmp(b,"ok",2)?0:-1;}
    return -1;
}

const char *ipc_title(void){return title;}
void ipc_preview(void){
    /* Explicit visual fixture invoked only by --preview, never in the live bar. */
    niri_event("{\"WorkspacesChanged\":{\"workspaces\":[{\"id\":1,\"idx\":1},{\"id\":2,\"idx\":2,\"is_focused\":true},{\"id\":3,\"idx\":3}]}}");
    snprintf(layout,sizeof layout,"English (US)");
    snprintf(title,sizeof title,"Preview · Sangui");
}
