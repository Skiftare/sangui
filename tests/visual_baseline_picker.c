/* Native chooser PNG fixture. Compile with file_chooser.c, file_picker.c, ui.c,
 * Cairo and GIO from the tree being compared, plus chooser_policy.blood and chooser_paint.blood ABI
 * built with tests/build_blood_test_abi.sh. No session bus or private files. */
#include "file_chooser.h"
#include <cairo/cairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv){
    if(argc!=5&&argc!=6)return 2;
    int scale=atoi(argv[2]);if(scale<1||scale>2)return 2;
    int kind;const char *title;char *path;
    const char *home=g_getenv("HOME");if(!home||!*home)return 2;
    if(!strcmp(argv[1],"image")){kind=FILE_CHOOSE_AVATAR;title="Choose profile image";path=g_build_filename(home,"Downloads",NULL);}
    else if(!strcmp(argv[1],"directory")){kind=FILE_CHOOSE_DIRECTORY;title="Choose project directory";path=g_strdup(home);}
    else if(!strcmp(argv[1],"save")){kind=FILE_CHOOSE_SAVE_PNG;title="Save screenshot as";path=g_build_filename(home,"Downloads","screenshot.png",NULL);}
    else return 2;
    static const uint32_t dark[]={0x17181c,0x22242a,0x353841,0xe9e9ef,0x9ca0ab,0xe36159,0x18191d,0x30333b};
    static const uint32_t light[]={0xece9e5,0xf7f5f2,0xcecaca,0x201e1d,0x656060,0xc44844,0xffffff,0xdfd7d2};
    FileChooser *c=file_chooser_begin_native(kind,path,title,"");g_free(path);
    if(!c||!file_chooser_is_native(c)){file_chooser_free(c);return 2;}
    cairo_surface_t *image=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,520*scale,430*scale);
    cairo_t *cr=cairo_create(image);cairo_scale(cr,scale,scale);
    const uint32_t *colors=!strcmp(argv[3],"Paper")?light:dark;
    file_chooser_native_draw(c,cr,0,0,520,430,colors);
    if(argc==6){
        if(!strcmp(argv[4],"caret")){file_chooser_native_click(c,100,60);file_chooser_native_input(c,FILE_PICK_SELECT_ALL,NULL);file_chooser_native_input(c,FILE_PICK_TEXT,"/tmp/Ünicode/а🦊");file_chooser_native_input(c,FILE_PICK_LEFT,NULL);}
        else if(!strcmp(argv[4],"select-all")){file_chooser_native_click(c,100,60);file_chooser_native_input(c,FILE_PICK_SELECT_ALL,NULL);}
        else if(!strcmp(argv[4],"scroll")){for(int i=0;i<18;i++)file_chooser_native_input(c,FILE_PICK_DOWN,NULL);}
        else return 2;
        file_chooser_native_draw(c,cr,0,0,520,430,colors);
    }
    int ok=cairo_status(cr)==CAIRO_STATUS_SUCCESS;
    cairo_destroy(cr);ok=ok&&cairo_surface_write_to_png(image,argv[argc-1])==CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(image);file_chooser_free(c);return ok?0:2;
}
