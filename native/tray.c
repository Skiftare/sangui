#define _GNU_SOURCE
#include "tray.h"
#include "icons.h"
#include "config.h"
#include <gio/gio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#define WATCH "org.kde.StatusNotifierWatcher"
#define WATCH_PATH "/StatusNotifierWatcher"
#define ITEM "org.kde.StatusNotifierItem"
static GDBusConnection*bus;
static GDBusNodeInfo*info;
static guint object_id,owner_sub,watch_sub,item_sub;
static bool watcher,changed,closing,previewing;
static int count;
static unsigned generation;
static uint64_t item_token;
static char host_name[100];
struct item {char*service,*path,*icon,*status,*menu,*theme_path,*stable,*title; cairo_surface_t*pix; unsigned serial;uint64_t token;bool item_is_menu;int preview_group;};
static struct item items[32];
static const char xml[]="<node><interface name='org.kde.StatusNotifierWatcher'>"
 "<method name='RegisterStatusNotifierItem'><arg type='s' direction='in'/></method>"
 "<method name='RegisterStatusNotifierHost'><arg type='s' direction='in'/></method>"
 "<property name='RegisteredStatusNotifierItems' type='as' access='read'/>"
 "<property name='IsStatusNotifierHostRegistered' type='b' access='read'/>"
 "<property name='ProtocolVersion' type='i' access='read'/>"
 "<signal name='StatusNotifierItemRegistered'><arg type='s'/></signal>"
 "<signal name='StatusNotifierItemUnregistered'><arg type='s'/></signal>"
 "<signal name='StatusNotifierHostRegistered'/></interface></node>";
static void release_item(struct item*i){g_free(i->service);g_free(i->path);g_free(i->icon);g_free(i->status);g_free(i->menu);g_free(i->theme_path);g_free(i->stable);g_free(i->title);if(i->pix)cairo_surface_destroy(i->pix);memset(i,0,sizeof *i);}
static int find(const char*s,const char*p){for(int i=0;i<count;i++)if(!strcmp(items[i].service,s)&&!strcmp(items[i].path,p))return i;return -1;}
static char*identifier(const struct item*i){return g_strconcat(i->service,i->path,NULL);}
static GVariant*registered(void){GVariantBuilder b;g_variant_builder_init(&b,G_VARIANT_TYPE("as"));for(int i=0;i<count;i++){char*s=identifier(&items[i]);g_variant_builder_add(&b,"s",s);g_free(s);}return g_variant_builder_end(&b);}
static void prop_signal(void){if(!watcher||!bus)return;GVariantBuilder b;g_variant_builder_init(&b,G_VARIANT_TYPE("a{sv}"));g_variant_builder_add(&b,"{sv}","RegisteredStatusNotifierItems",registered());g_dbus_connection_emit_signal(bus,NULL,WATCH_PATH,"org.freedesktop.DBus.Properties","PropertiesChanged",g_variant_new("(sa{sv}as)",WATCH,&b,NULL),NULL);}
static void item_signal(const char*name,const char*id){if(watcher&&bus)g_dbus_connection_emit_signal(bus,NULL,WATCH_PATH,WATCH,name,g_variant_new("(s)",id),NULL);}
static void remove_at(int n){char*id=identifier(&items[n]);release_item(&items[n]);memmove(items+n,items+n+1,(count-n-1)*sizeof items[0]);count--;memset(&items[count],0,sizeof items[0]);changed=true;item_signal("StatusNotifierItemUnregistered",id);g_free(id);prop_signal();}
static cairo_surface_t*pixmap(GVariant*v){
 if(!v||!g_variant_is_of_type(v,G_VARIANT_TYPE("a(iiay)")))return NULL;
 GVariantIter it;g_variant_iter_init(&it,v);GVariant*bytes=NULL;gint32 w,h;int best=100000;cairo_surface_t*out=NULL;
 while(g_variant_iter_next(&it,"(ii@ay)",&w,&h,&bytes)){
    gsize n=0;const guint8*p=g_variant_get_fixed_array(bytes,&n,1);
    int score=abs(w-24)+abs(h-24);
    if(w>0&&h>0&&w<=256&&h<=256&&n==(gsize)w*h*4&&score<best){
      cairo_surface_t*s=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h);
      if(cairo_surface_status(s)==CAIRO_STATUS_SUCCESS){uint8_t*d=cairo_image_surface_get_data(s);int stride=cairo_image_surface_get_stride(s);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){const guint8*v=p+4*(y*w+x);unsigned a=v[0];((uint32_t*)(d+y*stride))[x]=(a<<24)|(((v[1]*a+127)/255)<<16)|(((v[2]*a+127)/255)<<8)|((v[3]*a+127)/255);}
        cairo_surface_mark_dirty(s);if(out)cairo_surface_destroy(out);out=s;best=score;
      }else cairo_surface_destroy(s);
    }g_variant_unref(bytes);
 }return out;
}
struct refresh {char*s,*p;unsigned serial;};
static void received(GObject*object,GAsyncResult*res,gpointer data){
 struct refresh*r=data;GError*err=NULL;GVariant*reply=g_dbus_connection_call_finish(G_DBUS_CONNECTION(object),res,&err);
 int idx=find(r->s,r->p);
 if(!closing&&idx>=0&&items[idx].serial==r->serial&&reply){
   GVariant*dict=NULL;g_variant_get(reply,"(@a{sv})",&dict);struct item*i=&items[idx];const char*name=NULL,*status=NULL;
   g_variant_lookup(dict,"IconName","&s",&name);g_variant_lookup(dict,"Status","&s",&status);
   const char*stable=NULL,*title=NULL;g_variant_lookup(dict,"Id","&s",&stable);g_variant_lookup(dict,"Title","&s",&title);
   g_free(i->stable);g_free(i->title);
   i->stable=stable&&*stable&&strlen(stable)<192?g_strdup(stable):i->service[0]!=':'?g_strdup(i->service):NULL;
   i->title=title&&*title?g_strdup(title):i->stable?g_strdup(i->stable):g_strdup("Application");
   const char*menu=NULL,*tp=NULL;g_variant_lookup(dict,"Menu","&o",&menu);g_variant_lookup(dict,"IconThemePath","&s",&tp);
   g_free(i->menu);g_free(i->theme_path);i->menu=g_strdup(menu);i->theme_path=g_strdup(tp);
   gboolean is_menu=FALSE;g_variant_lookup(dict,"ItemIsMenu","b",&is_menu);i->item_is_menu=is_menu;
   g_free(i->icon);g_free(i->status);i->icon=g_strdup(name?name:"");i->status=g_strdup(status?status:"Active");
   GVariant*p=g_variant_lookup_value(dict,"IconPixmap",G_VARIANT_TYPE("a(iiay)"));
   if(i->pix)cairo_surface_destroy(i->pix);i->pix=pixmap(p);if(p)g_variant_unref(p);
   g_variant_unref(dict);changed=true;
 }
 if(reply)g_variant_unref(reply);if(err)g_error_free(err);g_free(r->s);g_free(r->p);g_free(r);
}
static void refresh(int n){
 if(!bus||n<0||n>=count)return;struct item*i=&items[n];struct refresh*r=g_new0(struct refresh,1);
 r->s=g_strdup(i->service);r->p=g_strdup(i->path);r->serial=i->serial=++generation;
 g_dbus_connection_call(bus,i->service,i->path,"org.freedesktop.DBus.Properties","GetAll",g_variant_new("(s)",ITEM),G_VARIANT_TYPE("(a{sv})"),G_DBUS_CALL_FLAGS_NONE,1000,NULL,received,r);
}
static void add(const char*sender,const char*value){
 if(!value||!*value||count>=32)return;char*s=NULL,*p=NULL;
 if(value[0]=='/'){s=g_strdup(sender);p=g_strdup(value);}
 else {const char*slash=strchr(value,'/');s=slash?g_strndup(value,slash-value):g_strdup(value);p=g_strdup(slash?slash:"/StatusNotifierItem");}
 if(!s||!g_dbus_is_name(s)||!g_variant_is_object_path(p)||find(s,p)>=0){g_free(s);g_free(p);return;}
 items[count]=(struct item){.service=s,.path=p,.status=g_strdup("Active"),.token=++item_token};int n=count++;refresh(n);char*id=identifier(&items[n]);item_signal("StatusNotifierItemRegistered",id);g_free(id);prop_signal();changed=true;
}
static GVariant*property(GDBusConnection*c,const char*sender,const char*obj,const char*iface,const char*name,GError**err,gpointer d){
 (void)c;(void)sender;(void)obj;(void)iface;(void)err;(void)d;
 if(!strcmp(name,"RegisteredStatusNotifierItems"))return registered();
 if(!strcmp(name,"IsStatusNotifierHostRegistered"))return g_variant_new_boolean(TRUE);
 if(!strcmp(name,"ProtocolVersion"))return g_variant_new_int32(0);return NULL;
}
static void method(GDBusConnection*c,const char*sender,const char*obj,const char*iface,const char*name,GVariant*p,GDBusMethodInvocation*inv,gpointer d){
 (void)c;(void)obj;(void)iface;(void)d;const char*v;g_variant_get(p,"(&s)",&v);
 if(!strcmp(name,"RegisterStatusNotifierItem")){
    /* A caller may register its own object path or its own bus name. */
    if(v[0]=='/')add(sender,v);
    else if(g_dbus_is_name(v)){
      GVariant*r=g_dbus_connection_call_sync(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",g_variant_new("(s)",v),G_VARIANT_TYPE("(s)"),G_DBUS_CALL_FLAGS_NONE,500,NULL,NULL);
      if(r){const char*owner;g_variant_get(r,"(&s)",&owner);if(!strcmp(owner,sender))add(sender,v);g_variant_unref(r);}
    }
 }else if(!strcmp(name,"RegisterStatusNotifierHost"))g_dbus_connection_emit_signal(bus,NULL,WATCH_PATH,WATCH,"StatusNotifierHostRegistered",NULL,NULL);
 g_dbus_method_invocation_return_value(inv,NULL);
}
static const GDBusInterfaceVTable vtable={.method_call=method,.get_property=property};
static void sync_items(GObject*object,GAsyncResult*result,gpointer data){
 (void)data;GVariant*r=g_dbus_connection_call_finish(G_DBUS_CONNECTION(object),result,NULL);if(!r)return;
 if(!watcher&&!closing){GVariant*v=NULL;g_variant_get(r,"(@v)",&v);GVariant*a=g_variant_get_variant(v);
 if(g_variant_is_of_type(a,G_VARIANT_TYPE("as"))){GVariantIter it;const char*s;g_variant_iter_init(&it,a);while(g_variant_iter_next(&it,"&s",&s))add(NULL,s);}
 g_variant_unref(a);g_variant_unref(v);}g_variant_unref(r);
}
static void connect_watcher(void){
 if(!bus||closing)return;
 GVariant*r=g_dbus_connection_call_sync(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","RequestName",g_variant_new("(su)",WATCH,4u),G_VARIANT_TYPE("(u)"),G_DBUS_CALL_FLAGS_NONE,500,NULL,NULL);
 guint32 code=0;if(r){g_variant_get(r,"(u)",&code);g_variant_unref(r);}
 watcher=code==1||code==4;
 if(watcher&&!object_id)object_id=g_dbus_connection_register_object(bus,WATCH_PATH,info->interfaces[0],&vtable,NULL,NULL,NULL);
 if(!watcher){
   g_dbus_connection_call(bus,WATCH,WATCH_PATH,WATCH,"RegisterStatusNotifierHost",g_variant_new("(s)",host_name),NULL,G_DBUS_CALL_FLAGS_NONE,1000,NULL,NULL,NULL);
   g_dbus_connection_call(bus,WATCH,WATCH_PATH,"org.freedesktop.DBus.Properties","Get",g_variant_new("(ss)",WATCH,"RegisteredStatusNotifierItems"),G_VARIANT_TYPE("(v)"),G_DBUS_CALL_FLAGS_NONE,1000,NULL,sync_items,NULL);
 }
}
static void watch_signal(GDBusConnection*c,const char*sender,const char*path,const char*iface,const char*signal,GVariant*p,gpointer d){
 (void)c;(void)sender;(void)path;(void)iface;(void)d;if(watcher||closing)return;
 const char*v=NULL;if(!strcmp(signal,"StatusNotifierItemRegistered")){g_variant_get(p,"(&s)",&v);add(NULL,v);}
 else if(!strcmp(signal,"StatusNotifierItemUnregistered")){g_variant_get(p,"(&s)",&v);for(int i=0;i<count;i++){char*id=identifier(&items[i]);bool same=!strcmp(id,v);g_free(id);if(same){remove_at(i);break;}}}
}
static void item_changed(GDBusConnection*c,const char*sender,const char*path,const char*iface,const char*sig,GVariant*p,gpointer d){
 (void)c;(void)sender;(void)iface;(void)sig;(void)p;(void)d;
 // Signals carry a unique sender while registered names may be well-known.
 for(int i=0;i<count;i++)if(!strcmp(items[i].path,path))refresh(i);
}
static void owner_changed(GDBusConnection*c,const char*sender,const char*path,const char*iface,const char*sig,GVariant*p,gpointer d){
 (void)c;(void)sender;(void)path;(void)iface;(void)sig;(void)d;const char*name,*old,*now;g_variant_get(p,"(&s&s&s)",&name,&old,&now);
 if(*old&&!*now){for(int i=count-1;i>=0;i--)if(!strcmp(items[i].service,name))remove_at(i);if(!strcmp(name,WATCH)){while(count)remove_at(count-1);connect_watcher();}}
}
int tray_open(void){
 if(bus)return 0;closing=false;bus=g_bus_get_sync(G_BUS_TYPE_SESSION,NULL,NULL);if(!bus)return -1;
 info=g_dbus_node_info_new_for_xml(xml,NULL);if(!info){tray_close();return -1;}
 snprintf(host_name,sizeof host_name,"org.kde.StatusNotifierHost-%ld",(long)getpid());
 GVariant*r=g_dbus_connection_call_sync(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","RequestName",g_variant_new("(su)",host_name,4u),G_VARIANT_TYPE("(u)"),G_DBUS_CALL_FLAGS_NONE,500,NULL,NULL);if(r)g_variant_unref(r);
 owner_sub=g_dbus_connection_signal_subscribe(bus,"org.freedesktop.DBus","org.freedesktop.DBus","NameOwnerChanged","/org/freedesktop/DBus",NULL,G_DBUS_SIGNAL_FLAGS_NONE,owner_changed,NULL,NULL);
 watch_sub=g_dbus_connection_signal_subscribe(bus,WATCH,WATCH,NULL,WATCH_PATH,NULL,G_DBUS_SIGNAL_FLAGS_NONE,watch_signal,NULL,NULL);
 item_sub=g_dbus_connection_signal_subscribe(bus,NULL,ITEM,NULL,NULL,NULL,G_DBUS_SIGNAL_FLAGS_NONE,item_changed,NULL,NULL);
 connect_watcher();return 0;
}
int tray_events(void){if(bus)for(int i=0;i<32&&g_main_context_pending(NULL);i++)g_main_context_iteration(NULL,FALSE);bool r=changed;changed=false;return r;}
static int group_indices(int hidden,int out[32]){
 int n=0;for(int i=0;i<count;i++)if((!items[i].status||strcmp(items[i].status,"Passive"))&&(previewing?items[i].preview_group:cfg_tray_hidden(items[i].stable))==hidden){
   int rank=cfg_tray_rank(items[i].stable,hidden),j=n;
   while(j>0&&cfg_tray_rank(items[out[j-1]].stable,hidden)>rank){out[j]=out[j-1];j--;}
   out[j]=i;n++;
 }
 return n;
}
static int group_index(int hidden,int n){int ids[32],count=group_indices(hidden,ids);return n>=0&&n<count?ids[n]:-1;}
int tray_group_count(int hidden){int ids[32];return group_indices(hidden,ids);}
int tray_count(void){return tray_group_count(0);}
uint64_t tray_token(int hidden,int index){int i=group_index(hidden,index);return i>=0?items[i].token:0;}
int tray_token_index(int hidden,uint64_t token){int ids[32],n=group_indices(hidden,ids);for(int i=0;i<n;i++)if(token&&items[ids[i]].token==token)return i;return -1;}
const char*tray_group_name(int hidden,int index){int i=group_index(hidden,index);return i>=0&&items[i].title?items[i].title:"Application";}
int tray_move(int from_hidden,int from,int to_hidden,int to){
 int source=group_index(from_hidden,from);if(source<0||!items[source].stable)return -1;
 int ids[32],n=group_indices(to_hidden,ids);const char*order[32];int used=0;const char*moved=items[source].stable;
 if(to<0||to>n)to=n;
 for(int i=0;i<=n;i++){
   if(i==to&&used<32)order[used++]=moved;
   if(i<n&&ids[i]!=source&&items[ids[i]].stable&&strcmp(items[ids[i]].stable,moved)&&used<32)order[used++]=items[ids[i]].stable;
 }
 int r=cfg_tray_order(order,used,to_hidden,moved);if(!r)changed=true;return r;
}
void tray_draw_group(cairo_t*cr,int hidden,int n,int x,int y,int size){
 int idx=group_index(hidden,n);if(idx<0)return;struct item*i=&items[idx];bool ok=false;
 if(i->icon&&*i->icon){
    GIcon*icon=NULL;
    if(g_path_is_absolute(i->icon)){GFile*f=g_file_new_for_path(i->icon);icon=g_file_icon_new(f);g_object_unref(f);}
    else if(i->theme_path&&g_path_is_absolute(i->theme_path)&&!strchr(i->icon,'/')){
      const char*ext[]={".png",".svg",".xpm"};
      for(int j=0;j<3&&!icon;j++){char*p=g_strdup_printf("%s/%s%s",i->theme_path,i->icon,ext[j]);if(g_file_test(p,G_FILE_TEST_IS_REGULAR)){GFile*f=g_file_new_for_path(p);icon=g_file_icon_new(f);g_object_unref(f);}g_free(p);}
    }
    if(!icon)icon=g_themed_icon_new(i->icon);ok=icon_draw(cr,icon,x,y,size);g_object_unref(icon);
 }
 if(!ok&&i->pix){int w=cairo_image_surface_get_width(i->pix),h=cairo_image_surface_get_height(i->pix);cairo_save(cr);cairo_translate(cr,x,y);cairo_scale(cr,(double)size/w,(double)size/h);cairo_set_source_surface(cr,i->pix,0,0);cairo_paint(cr);cairo_restore(cr);ok=true;}
 if(!ok){uint32_t c=cfg_color(C_MUTED);cairo_set_source_rgb(cr,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.);cairo_rectangle(cr,x+4,y+4,size-8,size-8);cairo_stroke(cr);}
}
void tray_draw(cairo_t*cr,int n,int x,int y,int size){tray_draw_group(cr,0,n,x,y,size);}
#define MENU_IFACE "com.canonical.dbusmenu"
static char*menu_service,*menu_path;
static int menu_stack[8],depth,nmenu;
static struct {int id;char*label;bool enabled,submenu,separator;int toggle;} menu_rows[32];
static void clear_menu_rows(void){for(int i=0;i<nmenu;i++)g_free(menu_rows[i].label);nmenu=0;}
void tray_menu_close(void){clear_menu_rows();g_clear_pointer(&menu_service,g_free);g_clear_pointer(&menu_path,g_free);depth=0;}
static void parse_menu(GVariant*root){
 clear_menu_rows();gint32 id;GVariant*props=NULL,*children=NULL;g_variant_get(root,"(i@a{sv}@av)",&id,&props,&children);g_variant_unref(props);
 GVariantIter it;g_variant_iter_init(&it,children);GVariant*v;
 while(nmenu<32&&(v=g_variant_iter_next_value(&it))){
   GVariant*node=g_variant_get_variant(v);if(g_variant_is_of_type(node,G_VARIANT_TYPE("(ia{sv}av)"))){
     GVariant*p=NULL,*kids=NULL;gint32 child;g_variant_get(node,"(i@a{sv}@av)",&child,&p,&kids);
     const char*label=NULL,*type=NULL,*child_display=NULL;gboolean visible=TRUE,enabled=TRUE;gint32 toggle=-1;
     g_variant_lookup(p,"label","&s",&label);g_variant_lookup(p,"type","&s",&type);g_variant_lookup(p,"children-display","&s",&child_display);
     g_variant_lookup(p,"visible","b",&visible);g_variant_lookup(p,"enabled","b",&enabled);g_variant_lookup(p,"toggle-state","i",&toggle);
     bool separator=type&&!strcmp(type,"separator");
     if(visible&&(label||separator)){
       int j=nmenu++;menu_rows[j].id=child;menu_rows[j].enabled=enabled&&!separator;menu_rows[j].submenu=child_display&&!strcmp(child_display,"submenu");menu_rows[j].separator=separator;menu_rows[j].toggle=toggle;
       if(separator)menu_rows[j].label=g_strdup("");
       else {GString*txt=g_string_new(NULL);for(const char*c=label;*c;c++)if(*c!='_')g_string_append_c(txt,*c);menu_rows[j].label=g_string_free(txt,FALSE);}
     }g_variant_unref(p);g_variant_unref(kids);
   }g_variant_unref(node);g_variant_unref(v);
 }g_variant_unref(children);
}
static bool load_menu(int root){
 if(!bus||!menu_service||!menu_path)return false;
 GVariant*a=g_dbus_connection_call_sync(bus,menu_service,menu_path,MENU_IFACE,"AboutToShow",g_variant_new("(i)",root),NULL,G_DBUS_CALL_FLAGS_NONE,450,NULL,NULL);if(a)g_variant_unref(a);
 GVariant*r=g_dbus_connection_call_sync(bus,menu_service,menu_path,MENU_IFACE,"GetLayout",g_variant_new("(iias)",root,1,NULL),G_VARIANT_TYPE("(u(ia{sv}av))"),G_DBUS_CALL_FLAGS_NONE,900,NULL,NULL);
 if(!r)return false;guint32 rev;GVariant*node;g_variant_get(r,"(u@(ia{sv}av))",&rev,&node);parse_menu(node);g_variant_unref(node);g_variant_unref(r);return nmenu>0;
}
int tray_menu_count(void){return nmenu;}
const char*tray_menu_label(int i){return i>=0&&i<nmenu?menu_rows[i].label:"";}
int tray_menu_enabled(int i){return i>=0&&i<nmenu&&menu_rows[i].enabled;}
int tray_menu_submenu(int i){return i>=0&&i<nmenu&&menu_rows[i].submenu;}
int tray_menu_toggle(int i){return i>=0&&i<nmenu?menu_rows[i].toggle:-1;}
int tray_menu_separator(int i){return i>=0&&i<nmenu&&menu_rows[i].separator;}
int tray_menu_select(int i){
 if(i<0||i>=nmenu||!menu_rows[i].enabled)return 0;
 int id=menu_rows[i].id;
 if(menu_rows[i].submenu&&depth<7){if(load_menu(id)){menu_stack[++depth]=id;return 0;}return 0;}
 g_dbus_connection_call(bus,menu_service,menu_path,MENU_IFACE,"Event",g_variant_new("(isvu)",id,"clicked",g_variant_new_int32(0),(guint32)(g_get_monotonic_time()/1000)),NULL,G_DBUS_CALL_FLAGS_NONE,1000,NULL,NULL,NULL);
 return 1;
}
int tray_menu_back(void){if(depth>0){depth--;load_menu(menu_stack[depth]);return 0;}return 1;}
int tray_activate_group(int hidden,int n,int button,int x,int y){
 int idx=group_index(hidden,n);if(!bus||idx<0)return 0;struct item*i=&items[idx];const char*m=button==0x111?"ContextMenu":button==0x112?"SecondaryActivate":"Activate";
 if((button==0x111||(button==0x110&&i->item_is_menu))&&i->menu&&strcmp(i->menu,"/NO_DBUSMENU")){
   tray_menu_close();menu_service=g_strdup(i->service);menu_path=g_strdup(i->menu);menu_stack[0]=0;
   if(load_menu(0))return 1;tray_menu_close();
 }
 g_dbus_connection_call(bus,i->service,i->path,ITEM,m,g_variant_new("(ii)",x,y),NULL,G_DBUS_CALL_FLAGS_NONE,1000,NULL,NULL,NULL);return 0;
}
int tray_activate(int n,int button,int x,int y){return tray_activate_group(0,n,button,x,y);}
void tray_close(void){
 tray_menu_close();closing=true;if(bus){if(owner_sub)g_dbus_connection_signal_unsubscribe(bus,owner_sub);if(watch_sub)g_dbus_connection_signal_unsubscribe(bus,watch_sub);if(item_sub)g_dbus_connection_signal_unsubscribe(bus,item_sub);if(object_id)g_dbus_connection_unregister_object(bus,object_id);
 if(watcher)g_dbus_connection_call_sync(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","ReleaseName",g_variant_new("(s)",WATCH),NULL,G_DBUS_CALL_FLAGS_NONE,500,NULL,NULL);
 g_dbus_connection_call_sync(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","ReleaseName",g_variant_new("(s)",host_name),NULL,G_DBUS_CALL_FLAGS_NONE,500,NULL,NULL);g_clear_object(&bus);}
 for(int i=0;i<count;i++)release_item(&items[i]);count=0;previewing=false;watcher=false;object_id=owner_sub=watch_sub=item_sub=0;if(info)g_dbus_node_info_unref(info);info=NULL;
}

void tray_menu_preview(void){
 tray_menu_close();
 const char*names[]={"Open application","Notifications","Keep in tray","","Offline action","Preferences","Exit"};
 for(int i=0;i<7;i++){menu_rows[i].id=i+1;menu_rows[i].label=g_strdup(names[i]);menu_rows[i].enabled=i!=3&&i!=4;menu_rows[i].submenu=i==5;menu_rows[i].separator=i==3;menu_rows[i].toggle=i==2?1:-1;}
 nmenu=7;
}

void tray_overflow_preview(void){
 tray_close();previewing=true;
 const char*names[]={"Blender","Chromium","GIMP","Mousepad","FreeCAD","Htop","Inkscape","KiCad","VLC","Audacity"};
 const char*icons[]={"blender","chromium","gimp","org.xfce.mousepad","org.freecad.FreeCAD","htop","org.inkscape.Inkscape","kicad","vlc","audacity"};
 for(int i=0;i<10;i++){items[i].token=++item_token;items[i].service=g_strdup("org.example.Preview");items[i].path=g_strdup_printf("/Preview/%d",i);items[i].title=g_strdup(names[i]);items[i].stable=g_strdup(names[i]);items[i].icon=g_strdup(icons[i]);items[i].status=g_strdup("Active");items[i].preview_group=i>=4;}count=10;
}
