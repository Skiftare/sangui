#define _GNU_SOURCE
#include "profile.h"
#include "paint.h"
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib.h>
#include <cairo/cairo.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <limits.h>
#include <math.h>
#include <errno.h>

#define AVATAR_BYTES (8u*1024u*1024u)
#define AVATAR_DIM 2048u
#define AVATAR_DECODE_DIM 192u
static struct {char name[129];bool avatar_requested;cairo_surface_t*avatar;} profile;

static bool valid_name(const char*s){
    if(!s||!*s||strlen(s)>128||!g_utf8_validate(s,-1,NULL)||g_utf8_strlen(s,-1)>64)return false;
    for(const char*p=s;*p;p=g_utf8_next_char(p)){gunichar c=g_utf8_get_char(p);if(g_unichar_iscntrl(c)||g_unichar_type(c)==G_UNICODE_FORMAT)return false;}
    return true;
}
static bool read_bytes(const char*path,uint8_t**out,size_t*count){
    if(!path||!g_path_is_absolute(path)||strlen(path)>=PATH_MAX)return false;
    // Do not block on FIFOs or follow a configured symlink. No URI/network APIs.
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(fd<0)return false;
    struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>AVATAR_BYTES){close(fd);return false;}
    size_t n=(size_t)st.st_size;uint8_t*p=malloc(n);if(!p){close(fd);return false;}
    size_t pos=0;while(pos<n){ssize_t r=read(fd,p+pos,n-pos);if(r<0&&errno==EINTR)continue;if(r<=0){free(p);close(fd);return false;}pos+=(size_t)r;}
    uint8_t extra;ssize_t r;do{r=read(fd,&extra,1);}while(r<0&&errno==EINTR);close(fd);
    if(r!=0){free(p);return false;}*out=p;*count=n;return true;
}
static unsigned be16(const uint8_t*p){return ((unsigned)p[0]<<8)|p[1];}
static unsigned be32(const uint8_t*p){return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3];}
static bool good_dims(unsigned w,unsigned h){return w&&h&&w<=AVATAR_DIM&&h<=AVATAR_DIM;}
// Check the actual encoded dimensions before passing any bytes to a decoder.
// This also rules out all formats other than PNG and JPEG, regardless of suffix.
static const char*format(const uint8_t*p,size_t n,unsigned*w,unsigned*h){
    static const uint8_t png[]={0x89,'P','N','G',13,10,26,10};
    if(n>=24&&!memcmp(p,png,sizeof png)&&be32(p+8)==13&&!memcmp(p+12,"IHDR",4)){
        *w=be32(p+16);*h=be32(p+20);return good_dims(*w,*h)?"png":NULL;
    }
    if(n<4||p[0]!=0xff||p[1]!=0xd8)return NULL;
    size_t i=2;while(i<n){
        if(p[i++]!=0xff)return NULL;while(i<n&&p[i]==0xff)i++;if(i>=n)return NULL;
        unsigned m=p[i++];if(m==0xda||m==0xd9||!m)return NULL;
        if(m==1||(m>=0xd0&&m<=0xd7))continue;
        if(n-i<2)return NULL;unsigned len=be16(p+i);if(len<2||len>n-i)return NULL;
        if(m>=0xc0&&m<=0xcf&&m!=0xc4&&m!=0xc8&&m!=0xcc){
            if(len<8)return NULL;*h=be16(p+i+3);*w=be16(p+i+5);return good_dims(*w,*h)?"jpeg":NULL;
        }i+=len;
    }return NULL;
}
struct decode_guard {bool seen,valid;unsigned w,h;};
static void size_prepared(GdkPixbufLoader*l,int w,int h,gpointer data){
    struct decode_guard*g=data;g->seen=true;g->valid=w>0&&h>0&&good_dims((unsigned)w,(unsigned)h)&&(unsigned)w==g->w&&(unsigned)h==g->h;
    if(!g->valid){gdk_pixbuf_loader_set_size(l,1,1);return;}
    double scale=fmin(1.0,(double)AVATAR_DECODE_DIM/fmax(w,h));
    gdk_pixbuf_loader_set_size(l,(int)fmax(1,floor(w*scale+.5)),(int)fmax(1,floor(h*scale+.5)));
}
static cairo_surface_t*to_surface(GdkPixbuf*p){
    int w=gdk_pixbuf_get_width(p),h=gdk_pixbuf_get_height(p),channels=gdk_pixbuf_get_n_channels(p),stride=gdk_pixbuf_get_rowstride(p);
    if(w<=0||h<=0||(unsigned)w>AVATAR_DECODE_DIM||(unsigned)h>AVATAR_DECODE_DIM||(channels!=3&&channels!=4))return NULL;
    cairo_surface_t*s=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);if(cairo_surface_status(s)!=CAIRO_STATUS_SUCCESS){cairo_surface_destroy(s);return NULL;}
    const uint8_t*src=gdk_pixbuf_get_pixels(p);uint8_t*dst=cairo_image_surface_get_data(s);int ds=cairo_image_surface_get_stride(s);
    for(int y=0;y<h;y++){uint32_t*out=(uint32_t*)(dst+(size_t)y*ds);const uint8_t*row=src+(size_t)y*stride;
        for(int x=0;x<w;x++){const uint8_t*v=row+x*channels;unsigned a=channels==4?v[3]:255;out[x]=(a<<24)|(((unsigned)v[0]*a+127)/255<<16)|(((unsigned)v[1]*a+127)/255<<8)|((unsigned)v[2]*a+127)/255;}}
    cairo_surface_mark_dirty(s);return s;
}
static cairo_surface_t*load_avatar(const char*path){
    uint8_t*bytes=NULL;size_t n=0;if(!read_bytes(path,&bytes,&n))return NULL;
    struct decode_guard guard={0};const char*type=format(bytes,n,&guard.w,&guard.h);if(!type){free(bytes);return NULL;}
    GdkPixbufLoader*l=gdk_pixbuf_loader_new_with_type(type,NULL);if(!l){free(bytes);return NULL;}
    g_signal_connect(l,"size-prepared",G_CALLBACK(size_prepared),&guard);
    bool ok=gdk_pixbuf_loader_write(l,bytes,n,NULL);free(bytes);bool closed=gdk_pixbuf_loader_close(l,NULL);
    GdkPixbuf*p=ok&&closed&&guard.seen&&guard.valid?gdk_pixbuf_loader_get_pixbuf(l):NULL;
    cairo_surface_t*s=p?to_surface(p):NULL;g_object_unref(l);return s;
}
void pulse_lock_profile_close(void){if(profile.avatar)cairo_surface_destroy(profile.avatar);memset(&profile,0,sizeof profile);}
void pulse_lock_profile_open(void){
    pulse_lock_profile_close();GKeyFile*k=g_key_file_new();char*config=g_build_filename(g_get_user_config_dir(),"sangui","config.ini",NULL);
    bool loaded=g_key_file_load_from_file(k,config,G_KEY_FILE_NONE,NULL);g_free(config);
    // The opt-in is evaluated first. With it off, do not even read avatar_path.
    if(loaded&&g_key_file_get_boolean(k,"profile","lock_greeting",NULL)){
        char*name=g_key_file_get_string(k,"profile","display_name",NULL);if(name){if(valid_name(name)){g_strstrip(name);if(valid_name(name))memcpy(profile.name,name,strlen(name)+1);}g_free(name);}
        char*path=g_key_file_get_string(k,"profile","avatar_path",NULL);if(path&&*path){profile.avatar_requested=true;profile.avatar=load_avatar(path);}g_free(path);
    }g_key_file_unref(k);
}
int pulse_lock_profile_name(uint8_t*out,uint64_t cap){size_t n=strlen(profile.name);if(n>cap)return 0;memcpy(out,profile.name,n);return (int)n;}
int pulse_lock_profile_avatar(void){return profile.avatar?2:profile.avatar_requested?1:0;}
static void rgb(cairo_t*c,uint32_t color){cairo_set_source_rgb(c,((color>>16)&255)/255.,((color>>8)&255)/255.,(color&255)/255.);}
static bool text_copy(char*out,const uint8_t*t,uint64_t n){if(!n||n>512||memchr(t,0,n)||!g_utf8_validate((const char*)t,(gssize)n,NULL))return false;memcpy(out,t,n);out[n]=0;return true;}
static void font(cairo_t*c,int size){cairo_select_font_face(c,"sans-serif",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_NORMAL);cairo_set_font_size(c,size);}
int pulse_lock_profile_measure(uint64_t h,const uint8_t*t,uint64_t n,int size){char b[517];if(!text_copy(b,t,n))return 0;Canvas*p=(Canvas*)(uintptr_t)h;cairo_save(p->cr);font(p->cr,size);cairo_text_extents_t e;cairo_text_extents(p->cr,b,&e);cairo_restore(p->cr);return (int)ceil(e.width);}
void pulse_lock_profile_text(uint64_t h,const uint8_t*t,uint64_t n,int x,int y,int w,int ht,int size,uint32_t ink){
    char b[517];if(w<=0||ht<=0||!text_copy(b,t,n))return;Canvas*p=(Canvas*)(uintptr_t)h;cairo_t*c=p->cr;
    cairo_save(c);cairo_rectangle(c,x,y,w,ht);cairo_clip(c);font(c,size);rgb(c,ink);cairo_text_extents_t e;cairo_text_extents(c,b,&e);
    if(e.width>w){char*end=b+n;while(end>b){end=g_utf8_find_prev_char(b,end);if(!end)break;memcpy(end,"…",4);cairo_text_extents(c,b,&e);if(e.width<=w)break;}}
    if(e.width<=w){cairo_move_to(c,x+(w-e.width)/2-e.x_bearing,y+(ht-e.height)/2-e.y_bearing);cairo_show_text(c,b);}cairo_restore(c);
}
void pulse_lock_profile_draw_avatar(uint64_t h,int x,int y,int size,uint32_t fill,uint32_t ink){
    if(!profile.avatar_requested||size<=0)return;Canvas*p=(Canvas*)(uintptr_t)h;cairo_t*c=p->cr;double r=size/2.0,cx=x+r,cy=y+r;
    cairo_save(c);cairo_arc(c,cx,cy,r,0,2*M_PI);cairo_clip(c);rgb(c,fill);cairo_paint(c);
    if(profile.avatar){
        int w=cairo_image_surface_get_width(profile.avatar),ht=cairo_image_surface_get_height(profile.avatar);double scale=fmax((double)size/w,(double)size/ht);
        cairo_translate(c,x+(size-w*scale)/2,y+(size-ht*scale)/2);cairo_scale(c,scale,scale);cairo_set_source_surface(c,profile.avatar,0,0);cairo_pattern_set_filter(cairo_get_source(c),CAIRO_FILTER_BILINEAR);cairo_paint(c);
    }else{
        rgb(c,ink);cairo_arc(c,cx,y+size*.35,size*.13,0,2*M_PI);cairo_fill(c);cairo_arc(c,cx,y+size*.83,size*.25,M_PI,2*M_PI);cairo_close_path(c);cairo_fill(c);
    }cairo_restore(c);
}
