/* Documentation-only fixture. All data is synthetic; no clipboard or display connection. */
#include "../../clipboard/native/panel.c"
#include <assert.h>
#include <glib.h>

static void add_text(struct clip_history *h, const char *text, uint64_t now){
    assert(clip_add(h,CLIP_TEXT,text,strlen(text),now));
}
static void save(struct clip_panel *p,const char *path,uint64_t now){
    clip_panel_frame(p,p->cr,now,false);
    sangui_clip_paint((uintptr_t)p,p->width);
    assert(cairo_surface_write_to_png(p->surface,path)==CAIRO_STATUS_SUCCESS);
}
int main(int argc,char **argv){
    assert(argc==4);
    struct clip_history *h=calloc(1,sizeof *h);assert(h);clip_enable(h,true);
    add_text(h,"Design review on Thursday",100);
    add_text(h,"https://example.org/design-notes",101);
    size_t n=0;char *data=NULL;
    assert(g_file_get_contents(argv[1],&data,&n,NULL));
    assert(clip_add(h,CLIP_PNG,data,n,102));g_free(data);
    add_text(h,"git switch -c feature/panel",103);
    add_text(h,"Build complete · 42 tests passed",104);
    assert(clip_pin(h,h->items[3].id,105));
    uint32_t roles[]={0x17181c,0x22242a,0xe9ebef,0xa2a5af,0xf48fa4,0x373a43,0x30333a};
    struct clip_panel *p=clip_panel_open(h,NULL,roles);assert(p);
    p->fixture=true;p->width=360;
    p->surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,720,808);
    p->cr=cairo_create(p->surface);cairo_scale(p->cr,2,2);
    clip_panel_begin(p,p->cr);
    clip_panel_select(p,2);
    save(p,argv[2],1000);
    clip_panel_query(p,"design",6);
    assert(clip_panel_visible(p)==2);
    save(p,argv[3],1001);
    clip_panel_close(p);
    return 0;
}
