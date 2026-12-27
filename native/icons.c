#include "icons.h"
#include "config.h"
#include <gio/gdesktopappinfo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib/gstdio.h>
#include <string.h>
static GHashTable*cache,*paths;
static cairo_surface_t*background_cache;static char*background_key;
static char*search_dir(const char*dir,const char*name){
 const char*ext[]={".png",".svg",".xpm"};
 for(int i=0;i<3;i++){char*p=g_strdup_printf("%s/%s%s",dir,name,ext[i]);if(g_file_test(p,G_FILE_TEST_IS_REGULAR))return p;g_free(p);}return NULL;
}
static char*theme_search(const char*root,const char*theme,const char*name,int depth){
 if(depth>4||!theme||!*theme||strchr(theme,'/'))return NULL;
 char*dir=g_build_filename(root,theme,NULL),*index=g_build_filename(dir,"index.theme",NULL);GKeyFile*k=g_key_file_new();char*result=NULL;
 const char*preferred[]={"scalable/apps","48x48/apps","64x64/apps","128x128/apps","256x256/apps","32x32/apps"};
 for(int i=0;i<6&&!result;i++){char*p=g_build_filename(dir,preferred[i],NULL);result=search_dir(p,name);g_free(p);}
 if(!result&&g_key_file_load_from_file(k,index,G_KEY_FILE_NONE,NULL)){
    char*dirs=g_key_file_get_string(k,"Icon Theme","Directories",NULL);if(dirs){
      char**items=g_strsplit(dirs,",",-1);
      // Prefer normal application contexts; do not allow directory traversal from manifest.
      for(int pass=0;pass<2&&!result;pass++)for(int i=0;items[i]&&!result;i++){
        if(strstr(items[i],"..")||items[i][0]=='/'||(!pass&&!strstr(items[i],"apps")))continue;
        char*p=g_build_filename(dir,items[i],NULL);result=search_dir(p,name);g_free(p);
      }
      g_strfreev(items);g_free(dirs);
    }
    if(!result){char*inh=g_key_file_get_string(k,"Icon Theme","Inherits",NULL);if(inh){char**items=g_strsplit(inh,",",-1);for(int i=0;items[i]&&!result;i++)result=theme_search(root,items[i],name,depth+1);g_strfreev(items);g_free(inh);}}
 }
 if(!result){const char*sub[]={"48x48/apps","scalable/apps","32x32/apps","64x64/apps","256x256/apps","128x128/apps","24x24/apps","16x16/apps","symbolic/apps","apps"};
 for(int i=0;i<10&&!result;i++){char*p=g_build_filename(dir,sub[i],NULL);result=search_dir(p,name);g_free(p);}}
 g_key_file_unref(k);g_free(index);g_free(dir);return result;
}
static char*resolve_uncached(const char*name){
 if(!name||!*name||strchr(name,'/')||strstr(name,".."))return NULL;
 const char*themes[]={cfg_icon_theme(),"hicolor","Adwaita","breeze"};
 const char*const*sys=g_get_system_data_dirs();char*root=g_build_filename(g_get_user_data_dir(),"icons",NULL);
 char*legacy=g_build_filename(g_get_home_dir(),".icons",NULL);char*result=NULL;
 for(int t=0;t<4&&!result;t++){
   result=theme_search(root,themes[t],name,0);if(!result)result=theme_search(legacy,themes[t],name,0);
   for(int i=0;sys[i]&&!result;i++){char*d=g_build_filename(sys[i],"icons",NULL);result=theme_search(d,themes[t],name,0);g_free(d);}
 }
 for(int i=0;sys[i]&&!result;i++){char*d=g_build_filename(sys[i],"pixmaps",NULL);result=search_dir(d,name);g_free(d);}
 g_free(root);g_free(legacy);return result;
}
static char*resolve(const char*name){
 if(!name||!*name)return NULL;
 if(!paths)paths=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
 char*key=g_strdup_printf("%s:%s",cfg_icon_theme(),name);const char*old=g_hash_table_lookup(paths,key);
 if(old){g_free(key);return *old?g_strdup(old):NULL;}
 if(g_hash_table_size(paths)>=192)g_hash_table_remove_all(paths);
 char*p=resolve_uncached(name);g_hash_table_insert(paths,key,g_strdup(p?p:""));return p;
}
static cairo_surface_t*load_image(const char*path,int w,int h){
 if(!path||!*path||w<=0||h<=0||w>2048||h>2048)return NULL;
 GdkPixbuf*p=gdk_pixbuf_new_from_file_at_scale(path,w,h,TRUE,NULL);if(!p)return NULL;
 int pw=gdk_pixbuf_get_width(p),ph=gdk_pixbuf_get_height(p),n=gdk_pixbuf_get_n_channels(p),stride=gdk_pixbuf_get_rowstride(p);const guchar*src=gdk_pixbuf_get_pixels(p);
 cairo_surface_t*s=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,pw,ph);
 if(cairo_surface_status(s)!=CAIRO_STATUS_SUCCESS){g_object_unref(p);cairo_surface_destroy(s);return NULL;}
 uint8_t*d=cairo_image_surface_get_data(s);int ds=cairo_image_surface_get_stride(s);
 for(int y=0;y<ph;y++)for(int x=0;x<pw;x++){const guchar*v=src+y*stride+x*n;unsigned a=n==4?v[3]:255;((uint32_t*)(d+y*ds))[x]=(a<<24)|(((v[0]*a+127)/255)<<16)|(((v[1]*a+127)/255)<<8)|((v[2]*a+127)/255);}
 cairo_surface_mark_dirty(s);g_object_unref(p);return s;
}
static cairo_surface_t*cached(const char*path,int size){
 if(!cache)cache=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,(GDestroyNotify)cairo_surface_destroy);
 char*k=g_strdup_printf("%s:%d",path,size);cairo_surface_t*s=g_hash_table_lookup(cache,k);
 if(s){g_free(k);return s;}if(g_hash_table_size(cache)>=96)g_hash_table_remove_all(cache);
 s=load_image(path,size,size);if(s)g_hash_table_insert(cache,k,s);else g_free(k);return s;
}
int icon_draw(cairo_t*cr,GIcon*icon,int x,int y,int size){
 if(!icon)return 0;char*p=NULL;
 if(G_IS_FILE_ICON(icon))p=g_file_get_path(g_file_icon_get_file(G_FILE_ICON(icon)));
 else if(G_IS_THEMED_ICON(icon)){const char*const*names=g_themed_icon_get_names(G_THEMED_ICON(icon));for(int i=0;names[i]&&!p;i++)p=resolve(names[i]);}
 if(!p)return 0;cairo_matrix_t mat;cairo_get_matrix(cr,&mat);double scale=mat.xx;if(scale<1||scale>4)scale=1;
 int px=(int)(size*scale+0.5);cairo_surface_t*s=cached(p,px);g_free(p);if(!s)return 0;
 int w=cairo_image_surface_get_width(s),h=cairo_image_surface_get_height(s);
 cairo_save(cr);cairo_translate(cr,x+(size-w/scale)/2,y+(size-h/scale)/2);cairo_scale(cr,1/scale,1/scale);cairo_set_source_surface(cr,s,0,0);cairo_paint(cr);cairo_restore(cr);return 1;
}
int icon_class(cairo_t*cr,const char*name,int x,int y,int size){
 if(!name||!*name||strchr(name,'/'))return 0;
 char*id=g_strconcat(name,".desktop",NULL);GDesktopAppInfo*a=g_desktop_app_info_new(id);g_free(id);
 if(!a){char*lower=g_ascii_strdown(name,-1);id=g_strconcat(lower,".desktop",NULL);a=g_desktop_app_info_new(id);g_free(lower);g_free(id);}
 int ok=0;if(a){ok=icon_draw(cr,g_app_info_get_icon(G_APP_INFO(a)),x,y,size);g_object_unref(a);}
 if(!ok){GIcon*i=g_themed_icon_new(name);ok=icon_draw(cr,i,x,y,size);g_object_unref(i);}return ok;
}
void background_clear(void){if(background_cache)cairo_surface_destroy(background_cache);background_cache=NULL;g_clear_pointer(&background_key,g_free);}
int image_background(cairo_t*cr,const char*path,int w,int h){
 if(!path||!*path){background_clear();return 0;}
 char*k=g_strdup_printf("%s:%dx%d",path,w,h);
 if(!background_key||strcmp(background_key,k)){background_clear();background_key=k;k=NULL;background_cache=load_image(path,w,h);}
 g_free(k);if(!background_cache)return 0;cairo_surface_t*s=background_cache;
 int iw=cairo_image_surface_get_width(s),ih=cairo_image_surface_get_height(s);cairo_save(cr);
 cairo_scale(cr,(double)w/iw,(double)h/ih);cairo_set_source_surface(cr,s,0,0);cairo_paint_with_alpha(cr,0.12);cairo_restore(cr);return 1;
}
static gboolean matched_file(gpointer key,gpointer value,gpointer data){(void)value;const char*path=data;size_t n=strlen(path);const char*k=key;return !strncmp(k,path,n)&&k[n]==':';}
void icons_invalidate_file(const char*path){if(cache&&path&&*path)g_hash_table_foreach_remove(cache,matched_file,(gpointer)path);}
void icons_clear(void){if(cache)g_hash_table_destroy(cache);cache=NULL;if(paths)g_hash_table_destroy(paths);paths=NULL;background_clear();}

GIcon *icon_override(const char*id){
 char*name=cfg_shortcut_field(id,1);if(!name)return NULL;GIcon*icon=NULL;
 if(g_path_is_absolute(name)){GFile*f=g_file_new_for_path(name);icon=g_file_icon_new(f);g_object_unref(f);}
 else if(!strchr(name,'/')&&!strstr(name,".."))icon=g_themed_icon_new(name);
 g_free(name);return icon;
}
