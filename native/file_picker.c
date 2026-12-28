#define _POSIX_C_SOURCE 200809L
#include "file_picker.h"
#include "chooser_policy_abi.h"
#include "ui.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define ROW_LIMIT 512
#define SCAN_LIMIT 4096
#define PATH_LIMIT 4095
#define ROW_H 29

typedef struct {char *name;bool dir;} PickerRow;
struct NativePicker {
    int kind,selected,offset,focus,caret;bool hidden,all,truncated;
    char *dir,*title,*path_text,*filename,*result;
    char notice[128];GPtrArray *rows;
    int x,y,w,h,body_top,visible,body_bottom,path_x,path_w,hidden_x,footer;
};
static bool text_ok(const char *text,size_t limit){
    if(!text||strnlen(text,limit+1)>limit||!g_utf8_validate(text,-1,NULL))return false;
    for(const char*p=text;*p;p=g_utf8_next_char(p))if(g_unichar_iscntrl(g_utf8_get_char(p)))return false;
    return true;
}
static void free_row(gpointer ptr){PickerRow *r=ptr;g_free(r->name);g_free(r);}
static int row_cmp(gconstpointer a,gconstpointer b){
    const PickerRow *ra=*(PickerRow *const*)a,*rb=*(PickerRow *const*)b;
    if(ra->dir!=rb->dir)return ra->dir?-1:1;
    int cmp=g_ascii_strcasecmp(ra->name,rb->name);return cmp?cmp:strcmp(ra->name,rb->name);
}
static bool save_mode(const NativePicker *p){return p->kind==FILE_CHOOSE_SAVE_PNG;}
static void set_notice(NativePicker *p,const char*message){g_strlcpy(p->notice,message,sizeof p->notice);}
static void focus(NativePicker *p,int which){p->focus=which;p->all=false;p->caret=(int)strlen(which==3?p->filename:p->path_text);}
static bool reload(NativePicker *p,const char *directory){
    if(!file_chooser_path_valid(FILE_CHOOSE_DIRECTORY,directory)){set_notice(p,"Choose an accessible local directory.");return false;}
    DIR *d=opendir(directory);if(!d){set_notice(p,"Cannot read this directory.");return false;}
    GPtrArray *rows=g_ptr_array_new_with_free_func(free_row);unsigned scanned=0;bool truncated=false;
    struct dirent *entry;
    while((entry=readdir(d))){
        if(++scanned>SCAN_LIMIT||rows->len>=ROW_LIMIT){truncated=true;break;}
        const char *name=entry->d_name;
        if(!strcmp(name,".")||!strcmp(name,"..")||(!p->hidden&&name[0]=='.')||!text_ok(name,255))continue;
        char *path=g_build_filename(directory,name,NULL);struct stat st;
        bool accessible=strlen(path)<=PATH_LIMIT&&!stat(path,&st);bool is_dir=accessible&&S_ISDIR(st.st_mode);
        int kind=save_mode(p)?FILE_CHOOSE_PNG:p->kind;
        bool included=accessible&&(is_dir||(kind!=FILE_CHOOSE_DIRECTORY&&S_ISREG(st.st_mode)&&file_chooser_path_valid(kind,path)));g_free(path);
        if(!included)continue;
        PickerRow *row=g_new0(PickerRow,1);row->name=g_strdup(name);row->dir=is_dir;g_ptr_array_add(rows,row);
    }
    closedir(d);g_ptr_array_sort(rows,row_cmp);
    char *copy=g_strdup(directory);g_ptr_array_unref(p->rows);p->rows=rows;g_free(p->dir);p->dir=copy;
    g_free(p->path_text);p->path_text=g_strdup(copy);p->selected=-1;p->offset=0;p->truncated=truncated;
    set_notice(p,truncated?"Directory list limited. Enter a full path.":"");focus(p,1);return true;
}
static PickerRow *selected(const NativePicker *p){return p->selected>=0&&(unsigned)p->selected<p->rows->len?g_ptr_array_index(p->rows,p->selected):NULL;}
static void reveal(NativePicker *p){p->offset=sangui_shm_picker_reveal(p->offset,p->selected,p->visible,p->rows->len);}
static void choose_row(NativePicker *p,int row){
    p->selected=CLAMP(row,-1,(int)p->rows->len-1);PickerRow *r=selected(p);
    if(save_mode(p)&&r&&!r->dir){g_free(p->filename);p->filename=g_strdup(r->name);}
    focus(p,1);reveal(p);
}
static int select_path(NativePicker *p,const char *path){
    if(!file_chooser_path_valid(p->kind,path)){set_notice(p,"Select a valid local path.");return 1;}
    g_free(p->result);p->result=g_strdup(path);return 2;
}
static int enter_row(NativePicker *p){
    PickerRow *r=selected(p);if(!r)return 0;
    char *path=g_build_filename(p->dir,r->name,NULL);int result=1;
    if(r->dir)reload(p,path);else if(save_mode(p)){g_free(p->filename);p->filename=g_strdup(r->name);focus(p,3);}else result=select_path(p,path);
    g_free(path);return result;
}
static int open_selection(NativePicker *p){
    if(p->focus==0&&strcmp(p->path_text,p->dir)){
        if(p->kind!=FILE_CHOOSE_DIRECTORY&&file_chooser_path_valid(FILE_CHOOSE_DIRECTORY,p->path_text)){reload(p,p->path_text);return 1;}
        return select_path(p,p->path_text);
    }
    PickerRow *r=selected(p);
    if(save_mode(p)){
        if(!*p->filename||strchr(p->filename,'/')){set_notice(p,"Enter a PNG filename.");return 1;}
        char *path=g_build_filename(p->dir,p->filename,NULL);int result=select_path(p,path);g_free(path);return result;
    }
    if(r){char *path=g_build_filename(p->dir,r->name,NULL);int result;
        if(r->dir&&p->kind!=FILE_CHOOSE_DIRECTORY){reload(p,path);result=1;}else result=select_path(p,path);g_free(path);return result;
    }
    if(p->kind==FILE_CHOOSE_DIRECTORY)return select_path(p,p->dir);
    set_notice(p,"Select a file first.");return 1;
}
static int parent_dir(NativePicker *p){char *parent=g_path_get_dirname(p->dir);reload(p,parent);g_free(parent);return 1;}
static int edit(NativePicker *p,int action,const char *text){
    char **field=p->focus==3?&p->filename:&p->path_text;size_t limit=p->focus==3?255:PATH_LIMIT;
    const char *insert=action==FILE_PICK_TEXT?text:"";int len=(int)strlen(*field);p->caret=CLAMP(p->caret,0,len);
    if(action==FILE_PICK_TEXT&&(!text_ok(insert,limit)||(p->focus==3&&strchr(insert,'/'))))return 0;
    int32_t v[4];int plan=sangui_shm_picker_edit_plan((const uint8_t*)*field,len,p->caret,p->all,action,strlen(insert),limit,v,4);
    if(!plan)return 0;
    if(plan==2){char *prefix=g_strndup(*field,(size_t)v[0]),*result=g_strconcat(prefix,insert,*field+v[1],NULL);g_free(prefix);g_free(*field);*field=result;}
    p->caret=v[2];p->all=v[3]!=0;return 1;
}
NativePicker *picker_new(int kind,const char *current,const char *title){
    NativePicker *p=g_new0(NativePicker,1);p->kind=kind;p->title=g_strdup(title);p->rows=g_ptr_array_new_with_free_func(free_row);p->dir=g_strdup("/");p->path_text=g_strdup("/");p->filename=g_strdup("Sangui.png");p->selected=-1;
    char *initial=NULL;
    if(*current){if(file_chooser_path_valid(FILE_CHOOSE_DIRECTORY,current))initial=g_strdup(current);else {initial=g_path_get_dirname(current);if(save_mode(p)){char *name=g_path_get_basename(current);if(text_ok(name,255)){g_free(p->filename);p->filename=name;}else g_free(name);}}}
    if(!initial||!file_chooser_path_valid(FILE_CHOOSE_DIRECTORY,initial)){g_free(initial);initial=g_strdup(g_get_home_dir());}
    if(!reload(p,initial))reload(p,"/");
    g_free(initial);return p;
}
void picker_free(NativePicker *p){if(p){g_ptr_array_unref(p->rows);g_free(p->dir);g_free(p->title);g_free(p->path_text);g_free(p->filename);g_free(p->result);g_free(p);}}
const char *picker_result(const NativePicker *p){return p->result;}
const char *picker_text(const NativePicker *p){return p->focus==3?p->filename:p->path_text;}
int picker_count(const NativePicker *p){return (int)p->rows->len;}
int picker_truncated(const NativePicker *p){return p->truncated;}
int picker_text_focus(const NativePicker *p){return p->focus==0||p->focus==3;}
int picker_input(NativePicker *p,int action,const char *text){
    switch(sangui_shm_picker_key(action,p->focus,selected(p)!=NULL,p->kind)){
        case 1:reload(p,g_get_home_dir());return 1;
        case 2:return parent_dir(p);
        case 3:return 3;
        case 4:if(file_chooser_path_valid(FILE_CHOOSE_DIRECTORY,p->path_text)){reload(p,p->path_text);return 1;}return select_path(p,p->path_text);
        case 5:return open_selection(p);
        case 6:return enter_row(p);
        case 7:p->hidden=!p->hidden;reload(p,p->dir);return 1;
        case 8:focus(p,sangui_shm_picker_tab(p->focus,p->kind));return 1;
        case 9:return edit(p,action,text);
        case 10:p->offset=sangui_shm_picker_scroll(p->offset,p->visible,p->rows->len,action);return 1;
        case 11:choose_row(p,sangui_shm_picker_move(p->selected,p->visible,p->rows->len,action));return 1;
        default:return 0;
    }
}
static int hit_action(const NativePicker *p,int x,int y){
    const int32_t layout[]={p->path_x,p->hidden_x,p->path_w,p->footer,p->body_top,p->body_bottom,p->visible,p->offset,p->rows->len};
    return sangui_shm_picker_target(p->x,p->y,p->w,p->h,p->kind,p->rows->len,layout,9,x,y);
}
int picker_target(const NativePicker *p,int x,int y){return hit_action(p,x,y);}
int picker_hit(const NativePicker *p,int x,int y){int hit=hit_action(p,x,y);return hit==3||hit==5?2:!!hit;}
int picker_click(NativePicker *p,int x,int y){
    int hit=hit_action(p,x,y);if(hit==1)return parent_dir(p);if(hit==2)return picker_input(p,FILE_PICK_HOME,NULL);
    if(hit==3){focus(p,0);return 1;}if(hit==4)return picker_input(p,FILE_PICK_HIDDEN,NULL);
    if(hit==5){focus(p,3);return 1;}if(hit==6)return 3;if(hit==7)return open_selection(p);
    if(hit>=100){int row=hit-100;if(row==p->selected)return enter_row(p);choose_row(p,row);return 1;}return 0;
}
static void rgb(cairo_t *cr,uint32_t color){cairo_set_source_rgb(cr,((color>>16)&255)/255.,((color>>8)&255)/255.,(color&255)/255.);}
extern int semantic_live_draw(cairo_t*,const char*,double,double,int,uint32_t) __attribute__((weak));
static void draw_glyph(cairo_t*cr,int kind,int x,int y,uint32_t color){
    const char*roles[]={"chevron-left",NULL,"folder","text","chevron-right"};if(semantic_live_draw&&kind>=0&&kind<5&&roles[kind]&&semantic_live_draw(cr,roles[kind],x,y,22,color))return;
    cairo_save(cr);rgb(cr,color);cairo_set_line_width(cr,1.6);cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);
    if(kind==0){cairo_move_to(cr,x+13,y+4);cairo_line_to(cr,x+6,y+11);cairo_line_to(cr,x+13,y+18);}
    else if(kind==1){cairo_move_to(cr,x+3,y+10);cairo_line_to(cr,x+11,y+3);cairo_line_to(cr,x+19,y+10);cairo_move_to(cr,x+6,y+8);cairo_line_to(cr,x+6,y+19);cairo_line_to(cr,x+16,y+19);cairo_line_to(cr,x+16,y+8);}
    else if(kind==2){cairo_move_to(cr,x+2,y+5);cairo_line_to(cr,x+9,y+5);cairo_line_to(cr,x+11,y+8);cairo_line_to(cr,x+20,y+8);cairo_line_to(cr,x+20,y+18);cairo_line_to(cr,x+2,y+18);cairo_close_path(cr);}
    else if(kind==4){cairo_move_to(cr,x+8,y+5);cairo_line_to(cr,x+15,y+11);cairo_line_to(cr,x+8,y+17);}
    else {cairo_move_to(cr,x+5,y+3);cairo_line_to(cr,x+14,y+3);cairo_line_to(cr,x+19,y+8);cairo_line_to(cr,x+19,y+19);cairo_line_to(cr,x+5,y+19);cairo_close_path(cr);cairo_move_to(cr,x+14,y+3);cairo_line_to(cr,x+14,y+8);cairo_line_to(cr,x+19,y+8);}
    cairo_stroke(cr);cairo_restore(cr);
}
static cairo_t *paint_cr(uint64_t h){return (cairo_t*)(uintptr_t)h;}
static NativePicker *paint_picker(uint64_t p){return (NativePicker*)(uintptr_t)p;}
void sangui_shm_picker_paint_clip(uint64_t h,int x,int y,int w,int ht){cairo_t*c=paint_cr(h);cairo_save(c);cairo_rectangle(c,x,y,w,ht);cairo_clip(c);}
void sangui_shm_picker_paint_restore(uint64_t h){cairo_restore(paint_cr(h));}
void sangui_shm_picker_paint_fill(uint64_t h,double x,int y,int w,int ht,int r,uint32_t color){ui_fill(paint_cr(h),x,y,w,ht,r,color);}
void sangui_shm_picker_paint_outline(uint64_t h,int x,int y,int w,int ht,int r,double line,uint32_t color){ui_outline(paint_cr(h),x,y,w,ht,r,line,color);}
void sangui_shm_picker_paint_center(uint64_t h,const uint8_t*t,uint64_t n,int x,int y,int w,int ht,int size,int bold,uint32_t color){if(n>128)return;char b[129];memcpy(b,t,n);b[n]=0;ui_center(paint_cr(h),b,x,y,w,ht,size,bold,color);}
void sangui_shm_picker_paint_text(uint64_t h,const uint8_t*t,uint64_t n,int x,int y,int ht,int size,int bold,uint32_t color){if(n>128)return;char b[129];memcpy(b,t,n);b[n]=0;ui_text(paint_cr(h),b,x,y,ht,size,bold,color);}
static const char *paint_string(NativePicker*p,int role,int row){
    switch(role){case 0:return p->title;case 1:return p->path_text;case 2:return p->filename;case 3:return ((PickerRow*)g_ptr_array_index(p->rows,row))->name;case 4:return p->notice[0]?p->notice:"Tab · arrows · Enter";default:return "";}
}
void sangui_shm_picker_paint_fit(uint64_t h,uint64_t p,int role,int row,int x,int y,int w,int ht,int size,int bold,uint32_t color){ui_text_fit(paint_cr(h),paint_string(paint_picker(p),role,row),x,y,w,ht,size,bold,color);}
double sangui_shm_picker_paint_prefix(uint64_t h,uint64_t p,int role){NativePicker*k=paint_picker(p);const char*t=paint_string(k,role,0);char *prefix=g_strndup(t,(size_t)CLAMP(k->caret,0,(int)strlen(t)));double w=ui_width(paint_cr(h),prefix,13,0);g_free(prefix);return w;}
void sangui_shm_picker_paint_glyph(uint64_t h,int kind,int x,int y,uint32_t color){draw_glyph(paint_cr(h),kind,x,y,color);}
int sangui_shm_picker_paint_directory(uint64_t p,int row){return ((PickerRow*)g_ptr_array_index(paint_picker(p)->rows,row))->dir;}
void picker_draw(NativePicker *p,cairo_t *cr,int x,int y,int w,int h,const uint32_t colors[8]){
    int32_t v[9];if(!cr||!colors||!sangui_shm_picker_layout(x,y,w,h,p->kind,p->rows->len,p->offset,v,9)){p->w=p->h=0;return;}
    p->x=x;p->y=y;p->w=w;p->h=h;p->path_x=v[0];p->hidden_x=v[1];p->path_w=v[2];p->footer=v[3];p->body_top=v[4];p->body_bottom=v[5];p->visible=v[6];p->offset=v[7];
    const int32_t state[]={p->focus,p->selected,p->all,p->hidden};
    sangui_shm_picker_paint((uint64_t)(uintptr_t)cr,(uint64_t)(uintptr_t)p,x,y,w,h,p->kind,v,9,state,4,colors,8);
}
