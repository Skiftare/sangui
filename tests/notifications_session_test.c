/* Run ONLY via the isolated bus command documented in notifications integration. */
#include "notifications_bus.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define SERVICE "org.freedesktop.Notifications"
#define OBJ "/org/freedesktop/Notifications"
#define DBUS "org.freedesktop.DBus"
#define DBUS_PATH "/org/freedesktop/DBus"
static GDBusConnection *connect_private(void){GError *e=NULL;GDBusConnection *c=g_dbus_connection_new_for_address_sync(g_getenv("DBUS_SESSION_BUS_ADDRESS"),G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT|G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,NULL,NULL,&e);if(e)fprintf(stderr,"private bus: %s\n",e->message);assert(c);return c;}
static unsigned request_name(GDBusConnection *c){GVariant *r=g_dbus_connection_call_sync(c,DBUS,DBUS_PATH,DBUS,"RequestName",g_variant_new("(su)",SERVICE,4u),G_VARIANT_TYPE("(u)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,1000,NULL,NULL);assert(r);guint32 code;g_variant_get(r,"(u)",&code);g_variant_unref(r);return code;}
static bool has_owner(GDBusConnection *c){GVariant *r=g_dbus_connection_call_sync(c,DBUS,DBUS_PATH,DBUS,"NameHasOwner",g_variant_new("(s)",SERVICE),G_VARIANT_TYPE("(b)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,1000,NULL,NULL);assert(r);gboolean yes;g_variant_get(r,"(b)",&yes);g_variant_unref(r);return yes;}
static void release_name(GDBusConnection *c){GVariant *r=g_dbus_connection_call_sync(c,DBUS,DBUS_PATH,DBUS,"ReleaseName",g_variant_new("(s)",SERVICE),G_VARIANT_TYPE("(u)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,1000,NULL,NULL);assert(r);g_variant_unref(r);}
typedef struct {GVariant *reply;GError *error;bool done;} Reply;
static void replied(GObject *source,GAsyncResult *r,gpointer userdata){Reply *o=userdata;o->reply=g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),r,&o->error);o->done=true;}
static void call(GDBusConnection *c,const char *method,GVariant *args,const GVariantType *type,Reply *o){memset(o,0,sizeof *o);g_dbus_connection_call(c,SERVICE,OBJ,SERVICE,method,args,type,G_DBUS_CALL_FLAGS_NO_AUTO_START,1500,NULL,replied,o);}
static void pump(void){while(g_main_context_iteration(NULL,FALSE)){}g_usleep(1000);}
static void await_reply(Reply *o){for(int i=0;i<2000&&!o->done;i++)pump();assert(o->done);}
static void await_queue(int kind){for(int i=0;i<1000&&sangui_shm_notice_next()!=kind;i++)pump();assert(sangui_shm_notice_next()==kind);}
static unsigned action_count,closed_count;
static void signal_received(GDBusConnection *c,const gchar *sender,const gchar *obj,const gchar *iface,const gchar *signal,GVariant *params,gpointer data){(void)c;(void)sender;(void)obj;(void)iface;(void)data;guint32 id,reason;const char *action;
    if(!strcmp(signal,"ActionInvoked")){g_variant_get(params,"(u&s)",&id,&action);assert(id==17&&!strcmp(action,"default"));action_count++;}
    else if(!strcmp(signal,"NotificationClosed")){g_variant_get(params,"(uu)",&id,&reason);assert(id==17&&reason==3);closed_count++;}}
int main(int argc,char **argv){
    if(argc!=2||strcmp(argv[1],"--isolated-session")||!g_getenv("DBUS_SESSION_BUS_ADDRESS")){fprintf(stderr,"Run with dbus-run-session -- ... --isolated-session\n");return 2;}
    GDBusConnection *client=connect_private();assert(!has_owner(client));
    assert(request_name(client)==1);
    assert(sangui_shm_notice_enable(1)==-2);assert(has_owner(client));
    assert(sangui_shm_notice_enable(0)==0&&has_owner(client));release_name(client);
    assert(sangui_shm_notice_enable(1)==1&&has_owner(client));assert(sangui_shm_notice_enable(1)==1);
    Reply r;call(client,"GetCapabilities",NULL,G_VARIANT_TYPE("(as)"),&r);await_reply(&r);assert(r.reply&&!r.error);char **caps;g_variant_get(r.reply,"(^as)",&caps);assert(g_strv_contains((const gchar*const*)caps,"actions")&&g_strv_contains((const gchar*const*)caps,"body"));assert(!g_strv_contains((const gchar*const*)caps,"icon-static"));g_strfreev(caps);g_variant_unref(r.reply);
    call(client,"GetServerInformation",NULL,G_VARIANT_TYPE("(ssss)"),&r);await_reply(&r);assert(r.reply&&!r.error);g_variant_unref(r.reply);
    guint sub=g_dbus_connection_signal_subscribe(client,SERVICE,SERVICE,NULL,OBJ,NULL,G_DBUS_SIGNAL_FLAGS_NONE,signal_received,NULL,NULL);
    const char *actions[]={"default","Open",NULL};GVariantBuilder hints;g_variant_builder_init(&hints,G_VARIANT_TYPE_VARDICT);
    call(client,"Notify",g_variant_new("(susss^as@a{sv}i)","Mock",0u,"","Fixture","Details",actions,g_variant_builder_end(&hints),1000),G_VARIANT_TYPE("(u)"),&r);
    await_queue(1);assert(sangui_shm_notice_number(4)==1);uint8_t b[256];int n=sangui_shm_notice_field(2,b,sizeof b);assert(n==7&&!memcmp(b,"Fixture",7));
    sangui_shm_notice_finish(17,1);await_reply(&r);guint32 id;assert(r.reply);g_variant_get(r.reply,"(u)",&id);assert(id==17);g_variant_unref(r.reply);
    const char *name=g_dbus_connection_get_unique_name(client);
    sangui_shm_notice_signal(17,0,(const uint8_t*)name,strlen(name),(const uint8_t*)"default",7);
    for(int i=0;i<1000&&!action_count;i++)pump();assert(action_count==1);
    call(client,"CloseNotification",g_variant_new("(u)",17u),G_VARIANT_TYPE("()"),&r);await_queue(2);assert(sangui_shm_notice_replace()==17);
    sangui_shm_notice_finish(17,1);sangui_shm_notice_signal(17,3,(const uint8_t*)name,strlen(name),NULL,0);await_reply(&r);assert(r.reply);g_variant_unref(r.reply);
    for(int i=0;i<1000&&!closed_count;i++)pump();assert(closed_count==1);
    call(client,"CloseNotification",g_variant_new("(u)",17u),G_VARIANT_TYPE("()"),&r);await_queue(2);sangui_shm_notice_finish(0,0);await_reply(&r);assert(!r.reply&&r.error);g_clear_error(&r.error);
    sangui_shm_notice_enable(0);assert(!has_owner(client));g_dbus_connection_signal_unsubscribe(client,sub);g_object_unref(client);puts("isolated notification D-Bus methods, signals and ownership: ok");
}
