/* Socketpair-only peer test. No session bus or desktop service is accessed. */
#include "../native/notifications_bus.c"
#include <assert.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
static GIOStream *stream(int fd){GError *e=NULL;GSocket *s=g_socket_new_from_fd(fd,&e);assert(s&&!e);GSocketConnection *c=g_socket_connection_factory_create_connection(s);g_object_unref(s);return G_IO_STREAM(c);}
typedef struct {GIOStream *io;GDBusConnection *conn;char *guid;} Pair;
static gpointer connect_server(gpointer data){Pair *p=data;GError *e=NULL;p->conn=g_dbus_connection_new_sync(p->io,p->guid,G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_SERVER|G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_ALLOW_ANONYMOUS|G_DBUS_CONNECTION_FLAGS_DELAY_MESSAGE_PROCESSING,NULL,NULL,&e);if(e)fprintf(stderr,"mock server: %s\n",e->message);assert(p->conn&&!e);return NULL;}
typedef struct {GDBusMessage *reply;GError *error;bool done;} Reply;
static void replied(GObject *source,GAsyncResult *r,gpointer userdata){Reply *o=userdata;o->reply=g_dbus_connection_send_message_with_reply_finish(G_DBUS_CONNECTION(source),r,&o->error);o->done=true;}
static void call(GDBusConnection *client,const char *method,GVariant *args,Reply *o){memset(o,0,sizeof *o);GDBusMessage *m=g_dbus_message_new_method_call(NULL,OBJ,SERVICE,method);g_dbus_message_set_sender(m,":1.23");if(args)g_dbus_message_set_body(m,args);g_dbus_connection_send_message_with_reply(client,m,G_DBUS_SEND_MESSAGE_FLAGS_NONE,1000,NULL,NULL,replied,o);g_object_unref(m);}
static void pump(void){while(g_main_context_iteration(NULL,FALSE)){}g_usleep(1000);}
static void reply(Reply *o,GDBusMessageType type){for(int i=0;i<1500&&!o->done;i++)pump();assert(o->done&&o->reply&&!o->error);assert(g_dbus_message_get_message_type(o->reply)==type);}
static void await_queue(int kind){for(int i=0;i<1000&&sangui_shm_notice_next()!=kind;i++)pump();assert(sangui_shm_notice_next()==kind);}
static unsigned actions,closed;
static GDBusMessage *filter(GDBusConnection *c,GDBusMessage *m,gboolean incoming,gpointer data){(void)c;(void)data;if(incoming&&g_dbus_message_get_message_type(m)==G_DBUS_MESSAGE_TYPE_SIGNAL){const char *member=g_dbus_message_get_member(m);guint32 id,reason;const char *action;
    if(!strcmp(member,"ActionInvoked")){g_variant_get(g_dbus_message_get_body(m),"(u&s)",&id,&action);assert(id==17&&!strcmp(action,"default"));assert(!strcmp(g_dbus_message_get_destination(m),":1.23"));g_atomic_int_inc((gint*)&actions);}
    else if(!strcmp(member,"NotificationClosed")){g_variant_get(g_dbus_message_get_body(m),"(uu)",&id,&reason);assert(id==17&&reason==3);g_atomic_int_inc((gint*)&closed);}}
    return m;}
int main(void){
    int fd[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
    Pair p={.io=stream(fd[0]),.guid=g_dbus_generate_guid()};GThread *t=g_thread_new("mock-notifications",connect_server,&p);
    GIOStream *cio=stream(fd[1]);GError *e=NULL;GDBusConnection *client=g_dbus_connection_new_sync(cio,NULL,G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT,NULL,NULL,&e);assert(client&&!e);g_thread_join(t);g_free(p.guid);
    /* Inject this mock transport instead of calling Enable on a real bus. Bus-name
       arbitration itself is covered by notifications_session_test on a disposable bus. */
    bus=p.conn;info=g_dbus_node_info_new_for_xml(xml,NULL);assert(info);owned=true;status=1;
    object_id=g_dbus_connection_register_object(bus,OBJ,info->interfaces[0],&vt,NULL,NULL,NULL);assert(object_id);g_dbus_connection_start_message_processing(bus);
    guint fid=g_dbus_connection_add_filter(client,filter,NULL,NULL);
    Reply r;call(client,"GetCapabilities",NULL,&r);reply(&r,G_DBUS_MESSAGE_TYPE_METHOD_RETURN);
    gchar **caps;g_variant_get(g_dbus_message_get_body(r.reply),"(^as)",&caps);assert(g_strv_contains((const gchar*const*)caps,"actions")&&!g_strv_contains((const gchar*const*)caps,"body-markup"));g_strfreev(caps);g_object_unref(r.reply);
    call(client,"GetServerInformation",NULL,&r);reply(&r,G_DBUS_MESSAGE_TYPE_METHOD_RETURN);g_object_unref(r.reply);
    const char *a[]={"default","Open",NULL};GVariantBuilder hints;g_variant_builder_init(&hints,G_VARIANT_TYPE_VARDICT);
    call(client,"Notify",g_variant_new("(susss^as@a{sv}i)","Mock",0u,"/etc/shadow","Fixture","Details",a,g_variant_builder_end(&hints),1000),&r);
    await_queue(1);assert(sangui_shm_notice_number(4)==1);uint8_t b[256];int n=sangui_shm_notice_field(2,b,sizeof b);assert(n==7&&!memcmp(b,"Fixture",7));
    sangui_shm_notice_finish(17,1);reply(&r,G_DBUS_MESSAGE_TYPE_METHOD_RETURN);guint32 id;g_variant_get(g_dbus_message_get_body(r.reply),"(u)",&id);assert(id==17);g_object_unref(r.reply);
    sangui_shm_notice_signal(17,0,(const uint8_t*)":1.23",5,(const uint8_t*)"default",7);
    for(int i=0;i<1000&&!g_atomic_int_get((gint*)&actions);i++)pump();assert(g_atomic_int_get((gint*)&actions)==1);
    call(client,"CloseNotification",g_variant_new("(u)",17u),&r);await_queue(2);assert(sangui_shm_notice_replace()==17);
    sangui_shm_notice_finish(17,1);sangui_shm_notice_signal(17,3,(const uint8_t*)":1.23",5,NULL,0);reply(&r,G_DBUS_MESSAGE_TYPE_METHOD_RETURN);g_object_unref(r.reply);
    for(int i=0;i<1000&&!g_atomic_int_get((gint*)&closed);i++)pump();assert(g_atomic_int_get((gint*)&closed)==1);
    call(client,"CloseNotification",g_variant_new("(u)",17u),&r);await_queue(2);sangui_shm_notice_finish(0,0);reply(&r,G_DBUS_MESSAGE_TYPE_ERROR);g_object_unref(r.reply);
    /* Do not ReleaseName on the peer: it has no bus daemon. */
    owned=false;stop();g_dbus_connection_remove_filter(client,fid);g_object_unref(client);g_object_unref(cio);g_object_unref(p.io);
    puts("notifications GDBus socketpair methods, replies and directed signals: ok");
}
