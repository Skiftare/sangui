#include "notifications_bus.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static GVariant *fixture(const char *summary,const char *body,const char *key){
    GVariantBuilder hints;g_variant_builder_init(&hints,G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&hints,"{sv}","urgency",g_variant_new_byte(9));
    g_variant_builder_add(&hints,"{sv}","resident",g_variant_new_boolean(TRUE));
    g_variant_builder_add(&hints,"{sv}","image-path",g_variant_new_string("https://never-fetch.invalid/image"));
    const char *actions[]={key,"Open","bad\nkey","Ignore","dangling",NULL};
    return g_variant_ref_sink(g_variant_new("(susss^as@a{sv}i)","Fake",42u,"/etc/shadow",summary,body,actions,g_variant_builder_end(&hints),-42));
}
int main(void){
    NoticeWire w;GVariant *v=fixture("Hello\nworld\xE2\x80\xAE!","Body\tline","default");
    assert(notice_wire_decode(v,":1.23",&w));
    assert(w.replace==42 && !strcmp(w.summary,"Hello world !")&&!strcmp(w.body,"Body line"));
    assert(w.urgency==1 && w.resident && w.timeout==-1 && w.action_count==1);
    assert(!strcmp(w.keys[0],"default")&&!strcmp(w.labels[0],"Open"));g_variant_unref(v);
    char huge[4097];memset(huge,'x',sizeof huge-1);huge[sizeof huge-1]=0;
    v=fixture(huge,huge,"default");assert(notice_wire_decode(v,":1.23",&w));
    assert(strlen(w.summary)<sizeof w.summary && strlen(w.body)<sizeof w.body);g_variant_unref(v);
    v=fixture("Тест","Привет","default");assert(notice_wire_decode(v,":1.23",&w));
    assert(!strcmp(w.summary,"Тест"));assert(!notice_wire_decode(v,"org.not.unique",&w));g_variant_unref(v);
    char *oversized=g_malloc0(300*1024);memset(oversized,'A',300*1024-1);
    v=fixture(oversized,"body","default");assert(!notice_wire_decode(v,":1.23",&w));g_variant_unref(v);g_free(oversized);
    puts("notifications wire sanitization: ok");
}
