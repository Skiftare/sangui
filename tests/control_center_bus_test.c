#define _POSIX_C_SOURCE 200809L
#include "../native/control_center.h"
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include <assert.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static int watchfd=-1;
static void method(GDBusConnection *c,const gchar *sender,const gchar *p,const gchar *i,const gchar *name,GVariant *args,GDBusMethodInvocation *inv,gpointer u) {
    (void)c;(void)sender;(void)p;(void)i;(void)u;
    assert(!strcmp(name,"Inhibit"));
    const char *what,*who,*reason,*mode;
    g_variant_get(args,"(&s&s&s&s)",&what,&who,&reason,&mode);
    assert(!strcmp(what,"idle:sleep")&&!strcmp(who,"Sangui")&&!strcmp(mode,"block"));
    assert(*reason);
    int fds[2];assert(pipe(fds)==0);
    watchfd=fds[0];
    GUnixFDList *list=g_unix_fd_list_new();
    int idx=g_unix_fd_list_append(list,fds[1],NULL);assert(idx>=0);
    g_dbus_method_invocation_return_value_with_unix_fd_list(inv,g_variant_new("(h)",idx),list);
    g_object_unref(list);close(fds[1]);
}
static const GDBusInterfaceVTable table={.method_call=method};
static gboolean closure(gpointer u) {
    if(watchfd<0)return G_SOURCE_CONTINUE;
    struct pollfd p={watchfd,POLLIN|POLLHUP,0};
    if(poll(&p,1,0)>0&&(p.revents&POLLHUP)) {
        close(watchfd);g_main_loop_quit(u);return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}
static void server(int ready) {
    GDBusConnection *b=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);assert(b);
    GVariant *r=g_dbus_connection_call_sync(b,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","RequestName",g_variant_new("(su)","org.freedesktop.login1",0),G_VARIANT_TYPE("(u)"),0,1000,NULL,NULL);assert(r);g_variant_unref(r);
    const char *xml="<node><interface name='org.freedesktop.login1.Manager'><method name='Inhibit'><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='h' direction='out'/></method></interface></node>";
    GDBusNodeInfo *info=g_dbus_node_info_new_for_xml(xml,NULL);assert(info);
    assert(g_dbus_connection_register_object(b,"/org/freedesktop/login1",info->interfaces[0],&table,NULL,NULL,NULL));
    assert(write(ready,"x",1)==1);close(ready);
    GMainLoop *loop=g_main_loop_new(NULL,FALSE);g_timeout_add(20,closure,loop);g_main_loop_run(loop);
    g_main_loop_unref(loop);g_dbus_node_info_unref(info);g_object_unref(b);
}
int main(void) {
    const char *address=getenv("DBUS_SESSION_BUS_ADDRESS");assert(address);
    assert(setenv("DBUS_SYSTEM_BUS_ADDRESS",address,1)==0);
    int fds[2];assert(pipe(fds)==0);pid_t child=fork();assert(child>=0);
    if(!child){close(fds[0]);server(fds[1]);_exit(0);}
    close(fds[1]);char ready;assert(read(fds[0],&ready,1)==1);close(fds[0]);
    sangui_shm_cc_enable(CC_CAFFEINE_MASK);
    int p[CC_FIELDS];sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_CAFFEINE]==0);
    assert(sangui_shm_cc_action(CC_CAFFEINE,1)==0);
    sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_CAFFEINE]==1);
    assert(sangui_shm_cc_action(CC_CAFFEINE,0)==0);
    sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_CAFFEINE]==0);
    sangui_shm_cc_enable(0);
    int code;assert(waitpid(child,&code,0)==child&&WIFEXITED(code)&&WEXITSTATUS(code)==0);
    puts("Mock logind: actual inhibitor FD closes on explicit off");
}
