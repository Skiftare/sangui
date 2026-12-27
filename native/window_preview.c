#define _GNU_SOURCE
/* Protocol definitions: wlroots foreign-toplevel (Ilia Bozhinov, 2018);
 * Hyprland toplevel-export (Vaxry, 2022), toplevel-mapping (WhySoBad, 2025).
 * Licenses in THIRD_PARTY_NOTICES.md. */
#include "window_preview.h"
#include <wayland-client.h>
#include <glib.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <unistd.h>
#include <poll.h>
#include <errno.h>

static const struct wl_interface foreign_iface,foreign_manager_iface,map_iface,map_manager_iface,export_iface,frame_iface;
static const struct wl_interface ext_iface={"ext_foreign_toplevel_handle_v1",1,0,NULL,0,NULL};
static const struct wl_interface *foreign_new[]={&foreign_iface},*out_type[]={&wl_output_interface};
static const struct wl_message foreign_manager_requests[]={{"stop","",NULL}};
static const struct wl_message foreign_manager_events[]={{"toplevel","n",foreign_new},{"finished","",NULL}};
static const struct wl_message foreign_events[]={{"title","s",NULL},{"app_id","s",NULL},{"output_enter","o",out_type},{"output_leave","o",out_type},{"state","a",NULL},{"done","",NULL},{"closed","",NULL}};
static const struct wl_interface foreign_iface={"zwlr_foreign_toplevel_handle_v1",1,0,NULL,7,foreign_events};
static const struct wl_interface foreign_manager_iface={"zwlr_foreign_toplevel_manager_v1",1,1,foreign_manager_requests,2,foreign_manager_events};
static const struct wl_interface *map_ext_types[]={&map_iface,&ext_iface},*map_wlr_types[]={&map_iface,&foreign_iface};
static const struct wl_message map_manager_requests[]={{"get_window_for_toplevel","no",map_ext_types},{"get_window_for_toplevel_wlr","no",map_wlr_types},{"destroy","",NULL}};
static const struct wl_message map_requests[]={{"destroy","",NULL}},map_events[]={{"window_address","uu",NULL},{"failed","",NULL}};
static const struct wl_interface map_iface={"hyprland_toplevel_window_mapping_handle_v1",1,1,map_requests,2,map_events};
static const struct wl_interface map_manager_iface={"hyprland_toplevel_mapping_manager_v1",1,3,map_manager_requests,0,NULL};
static const struct wl_interface *export_types[]={&frame_iface,NULL,NULL},*export_wlr_types[]={&frame_iface,NULL,&foreign_iface},*copy_types[]={&wl_buffer_interface,NULL};
static const struct wl_message export_requests[]={{"capture_toplevel","niu",export_types},{"destroy","",NULL},{"capture_toplevel_with_wlr_toplevel_handle","2nio",export_wlr_types}};
static const struct wl_message frame_requests[]={{"copy","oi",copy_types},{"destroy","",NULL}};
static const struct wl_message frame_events[]={{"buffer","uuuu",NULL},{"damage","uuuu",NULL},{"flags","u",NULL},{"ready","uuu",NULL},{"failed","",NULL},{"linux_dmabuf","uuu",NULL},{"buffer_done","",NULL}};
static const struct wl_interface export_iface={"hyprland_toplevel_export_manager_v1",2,3,export_requests,0,NULL};
static const struct wl_interface frame_iface={"hyprland_toplevel_export_frame_v1",2,2,frame_requests,7,frame_events};

typedef struct Job Job;
struct Foreign{Job*job;struct wl_proxy*handle,*mapping;bool closed;};
struct Job{
 uint64_t address;int cancelled,finished;GThread*thread;cairo_surface_t*result;
 struct wl_display*display;struct wl_shm*shm;struct wl_proxy*foreign,*mapping,*export,*frame;
 struct Foreign handles[128];int nhandles;bool enumerated,complete,success,inverted;
 uint32_t format,w,h,stride;void*pixels;size_t bytes;struct wl_buffer*buffer;
};
static Job*current;
static int wake_fd=-1;
static bool address_parse(const char*s,uint64_t*out){
 if(!s||strncmp(s,"0x",2)||!s[2]||strlen(s)>18||strspn(s+2,"0123456789abcdefABCDEF")!=strlen(s+2))return false;
 *out=strtoull(s+2,NULL,16);return *out!=0;
}
static bool frame_valid(uint32_t f,uint32_t w,uint32_t h,uint32_t stride){
 return (f==WL_SHM_FORMAT_XRGB8888||f==WL_SHM_FORMAT_ARGB8888||f==WL_SHM_FORMAT_XBGR8888||f==WL_SHM_FORMAT_ABGR8888)&&w&&h&&w<=8192&&h<=8192&&stride>=w*4&&stride%4==0&&(uint64_t)stride*h<=32u*1024u*1024u;
}
static void frame_buffer(void*d,struct wl_proxy*p,uint32_t f,uint32_t w,uint32_t h,uint32_t stride){(void)p;Job*j=d;j->format=f;j->w=w;j->h=h;j->stride=stride;}
static void frame_damage(void*d,struct wl_proxy*p,uint32_t x,uint32_t y,uint32_t w,uint32_t h){(void)d;(void)p;(void)x;(void)y;(void)w;(void)h;}
static void frame_flags(void*d,struct wl_proxy*p,uint32_t flags){(void)p;((Job*)d)->inverted=!!(flags&1);}
static void frame_ready(void*d,struct wl_proxy*p,uint32_t hi,uint32_t lo,uint32_t ns){(void)p;(void)hi;(void)lo;(void)ns;Job*j=d;j->success=j->pixels!=NULL;j->complete=true;}
static void frame_failed(void*d,struct wl_proxy*p){(void)p;((Job*)d)->complete=true;}
static void frame_dmabuf(void*d,struct wl_proxy*p,uint32_t f,uint32_t w,uint32_t h){(void)d;(void)p;(void)f;(void)w;(void)h;}
static void frame_buffers(void*d,struct wl_proxy*p){
 Job*j=d;if(j->buffer||g_atomic_int_get(&j->cancelled)||!frame_valid(j->format,j->w,j->h,j->stride)){j->complete=true;return;}
 j->bytes=(size_t)j->stride*j->h;int fd=memfd_create("sangui-preview",MFD_CLOEXEC);
 if(fd<0||ftruncate(fd,j->bytes)){if(fd>=0)close(fd);j->complete=true;return;}
 j->pixels=mmap(NULL,j->bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
 if(j->pixels==MAP_FAILED){j->pixels=NULL;close(fd);j->complete=true;return;}
 struct wl_shm_pool*pool=wl_shm_create_pool(j->shm,fd,(int)j->bytes);close(fd);
 if(!pool){j->complete=true;return;}j->buffer=wl_shm_pool_create_buffer(pool,0,j->w,j->h,j->stride,j->format);wl_shm_pool_destroy(pool);
 if(!j->buffer){j->complete=true;return;}
 wl_proxy_marshal_flags(p,0,NULL,2,0,j->buffer,1);
}
#define CB(f) ((void(*)(void))(f))
static void (*frame_listener[])(void)={CB(frame_buffer),CB(frame_damage),CB(frame_flags),CB(frame_ready),CB(frame_failed),CB(frame_dmabuf),CB(frame_buffers)};
static void map_address(void*d,struct wl_proxy*p,uint32_t hi,uint32_t lo){
 (void)p;struct Foreign*f=d;Job*j=f->job;
 if(j->frame||j->complete||f->closed||g_atomic_int_get(&j->cancelled)||(((uint64_t)hi<<32)|lo)!=j->address)return;
 j->frame=wl_proxy_marshal_flags(j->export,2,&frame_iface,2,0,NULL,0,f->handle);
 if(!j->frame||wl_proxy_add_listener(j->frame,frame_listener,j)<0)j->complete=true;
}
static void map_failed(void*d,struct wl_proxy*p){(void)d;(void)p;}
static void (*map_listener[])(void)={CB(map_address),CB(map_failed)};
static void foreign_text(void*d,struct wl_proxy*p,const char*t){(void)d;(void)p;(void)t;}
static void foreign_output(void*d,struct wl_proxy*p,struct wl_output*o){(void)d;(void)p;(void)o;}
static void foreign_state(void*d,struct wl_proxy*p,struct wl_array*a){(void)d;(void)p;(void)a;}
static void foreign_done(void*d,struct wl_proxy*p){
 struct Foreign*f=d;Job*j=f->job;
 if(!f->mapping&&!f->closed&&j->mapping&&j->export&&j->shm&&!g_atomic_int_get(&j->cancelled)){
   f->mapping=wl_proxy_marshal_flags(j->mapping,1,&map_iface,1,0,NULL,p);
   if(f->mapping)wl_proxy_add_listener(f->mapping,map_listener,f);
 }
}
static void foreign_closed(void*d,struct wl_proxy*p){(void)p;((struct Foreign*)d)->closed=true;}
static void (*foreign_listener[])(void)={CB(foreign_text),CB(foreign_text),CB(foreign_output),CB(foreign_output),CB(foreign_state),CB(foreign_done),CB(foreign_closed)};
static void foreign_new_handle(void*d,struct wl_proxy*p,struct wl_proxy*h){
 (void)p;Job*j=d;if(j->nhandles>=128){j->complete=true;return;}
 struct Foreign*f=&j->handles[j->nhandles++];f->job=j;f->handle=h;wl_proxy_add_listener(h,foreign_listener,f);
}
static void foreign_finished(void*d,struct wl_proxy*p){(void)p;Job*j=d;if(!j->frame)j->complete=true;}
static void (*manager_listener[])(void)={CB(foreign_new_handle),CB(foreign_finished)};
static void shm_format(void*d,struct wl_shm*s,uint32_t fmt){(void)d;(void)s;(void)fmt;}
static const struct wl_shm_listener shm_listener={.format=shm_format};
static void global(void*d,struct wl_registry*r,uint32_t name,const char*iface,uint32_t version){
 Job*j=d;
 if(!strcmp(iface,foreign_manager_iface.name)&&!j->foreign){j->foreign=wl_registry_bind(r,name,&foreign_manager_iface,1);if(j->foreign)wl_proxy_add_listener(j->foreign,manager_listener,j);}
 else if(!strcmp(iface,map_manager_iface.name)&&!j->mapping)j->mapping=wl_registry_bind(r,name,&map_manager_iface,1);
 else if(!strcmp(iface,export_iface.name)&&version>=2&&!j->export)j->export=wl_registry_bind(r,name,&export_iface,2);
 else if(!strcmp(iface,wl_shm_interface.name)&&!j->shm){j->shm=wl_registry_bind(r,name,&wl_shm_interface,1);if(j->shm)wl_shm_add_listener(j->shm,&shm_listener,j);}
}
static void global_remove(void*d,struct wl_registry*r,uint32_t name){(void)d;(void)r;(void)name;}
static const struct wl_registry_listener registry_listener={.global=global,.global_remove=global_remove};
static void sync_done(void*d,struct wl_callback*c,uint32_t serial){(void)serial;wl_callback_destroy(c);Job*j=d;j->enumerated=true;}
static const struct wl_callback_listener sync_listener={.done=sync_done};

static cairo_surface_t*thumbnail(Job*j){
 if(!j->success||!j->pixels||g_atomic_int_get(&j->cancelled))return NULL;
 if(j->format==WL_SHM_FORMAT_XBGR8888||j->format==WL_SHM_FORMAT_ABGR8888)
   for(uint32_t y=0;y<j->h;y++){uint32_t*p=(uint32_t*)((char*)j->pixels+y*j->stride);for(uint32_t x=0;x<j->w;x++){uint32_t c=p[x];p[x]=(c&0xff00ff00)|((c&255)<<16)|((c>>16)&255);}}
 cairo_format_t fmt=j->format==WL_SHM_FORMAT_ARGB8888||j->format==WL_SHM_FORMAT_ABGR8888?CAIRO_FORMAT_ARGB32:CAIRO_FORMAT_RGB24;
 cairo_surface_t*src=cairo_image_surface_create_for_data(j->pixels,fmt,j->w,j->h,j->stride);
 if(cairo_surface_status(src)!=CAIRO_STATUS_SUCCESS){cairo_surface_destroy(src);return NULL;}
 double scale=272.0/j->w;if(146.0/j->h<scale)scale=146.0/j->h;
 int w=(int)(j->w*scale+.5),h=(int)(j->h*scale+.5);if(w<1)w=1;if(h<1)h=1;
 cairo_surface_t*out=cairo_image_surface_create(CAIRO_FORMAT_RGB24,w,h);
 if(cairo_surface_status(out)!=CAIRO_STATUS_SUCCESS){cairo_surface_destroy(out);cairo_surface_destroy(src);return NULL;}
 cairo_t*cr=cairo_create(out);cairo_set_source_rgb(cr,.07,.07,.09);cairo_paint(cr);
 if(j->inverted){cairo_translate(cr,0,h);cairo_scale(cr,(double)w/j->w,-(double)h/j->h);}
 else cairo_scale(cr,(double)w/j->w,(double)h/j->h);
 cairo_set_source_surface(cr,src,0,0);cairo_paint(cr);cairo_destroy(cr);cairo_surface_destroy(src);return out;
}
static gpointer worker(gpointer data){
 Job*j=data;j->display=wl_display_connect(NULL);
 if(j->display){
   struct wl_registry*r=wl_display_get_registry(j->display);if(r){
     wl_registry_add_listener(r,&registry_listener,j);
     struct wl_callback*cb=wl_display_sync(j->display);if(cb)wl_callback_add_listener(cb,&sync_listener,j);
     gint64 end=g_get_monotonic_time()+500000;
     while(!j->complete&&!g_atomic_int_get(&j->cancelled)&&g_get_monotonic_time()<end){
       if(wl_display_dispatch_pending(j->display)<0)break;
       if(j->enumerated&&(!j->foreign||!j->mapping||!j->export||!j->shm))break;
       short e=POLLIN;if(wl_display_flush(j->display)<0){if(errno!=EAGAIN)break;e|=POLLOUT;}
       struct pollfd fd={.fd=wl_display_get_fd(j->display),.events=e};
       int n=poll(&fd,1,25);if(n<0&&errno!=EINTR)break;if(n<=0)continue;
       if(fd.revents&(POLLERR|POLLHUP|POLLNVAL))break;
       if((fd.revents&POLLIN)&&wl_display_dispatch(j->display)<0)break;
     }
   }
   j->result=thumbnail(j);
   /* Disconnect rather than destroy possibly stale protocol objects on a closing-window race. */
   wl_display_disconnect(j->display);
 }
 if(j->pixels)munmap(j->pixels,j->bytes);
 g_atomic_int_set(&j->finished,1);if(wake_fd>=0){uint64_t one=1;(void)write(wake_fd,&one,sizeof one);}return NULL;
}
int window_preview_start(const char*address){
 uint64_t addr;if(current||!address_parse(address,&addr))return 0;
 if(wake_fd<0)wake_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
 Job*j=g_new0(Job,1);j->address=addr;GError*err=NULL;j->thread=g_thread_try_new("sangui-window-preview",worker,j,&err);
 if(!j->thread){g_clear_error(&err);g_free(j);return 0;}current=j;return 1;
}
int window_preview_ready(void){return current&&g_atomic_int_get(&current->finished);}
int window_preview_busy(void){return current!=NULL;}
int window_preview_fd(void){return wake_fd;}
cairo_surface_t*window_preview_take(void){
 if(!window_preview_ready())return NULL;Job*j=current;current=NULL;g_thread_join(j->thread);uint64_t n;if(wake_fd>=0)(void)read(wake_fd,&n,sizeof n);
 cairo_surface_t*image=j->result;if(g_atomic_int_get(&j->cancelled)&&image){cairo_surface_destroy(image);image=NULL;}g_free(j);return image;
}
void window_preview_cancel(void){if(current)g_atomic_int_set(&current->cancelled,1);}
void window_preview_shutdown(void){window_preview_cancel();if(current){g_thread_join(current->thread);if(current->result)cairo_surface_destroy(current->result);g_free(current);current=NULL;}if(wake_fd>=0)close(wake_fd);wake_fd=-1;}
