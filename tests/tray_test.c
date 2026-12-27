#include "../native/tray.c"
#include <assert.h>
#include <glib/gstdio.h>
int main(void){
 char*temp_root=g_dir_make_tmp("sangui-tray-XXXXXX",NULL);assert(temp_root);g_setenv("XDG_CONFIG_HOME",temp_root,TRUE);cfg_load();
 GVariantBuilder b;g_variant_builder_init(&b,G_VARIANT_TYPE("a(iiay)"));
 const guint8 bytes[]={255,255,0,0,128,0,255,0};
 GVariant*a=g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,bytes,8,1);
 g_variant_builder_add(&b,"(ii@ay)",2,1,a);
 GVariant*v=g_variant_ref_sink(g_variant_builder_end(&b));cairo_surface_t*s=pixmap(v);assert(s);
 cairo_surface_flush(s);uint32_t*p=(uint32_t*)cairo_image_surface_get_data(s);
 assert(p[0]==0xffff0000 && p[1]==0x80008000);
 cairo_surface_destroy(s);g_variant_unref(v);
 add(":1.23","/StatusNotifierItem");assert(count==1&&tray_count()==1);
 add(":1.23","/StatusNotifierItem");assert(count==1);
 add(NULL,"org.example.App/StatusNotifierItem");assert(count==2);
 items[0].stable=g_strdup("telegram");items[1].stable=g_strdup("discord");
 uint64_t token=tray_token(0,0);assert(token&&tray_token_index(0,token)==0);
 assert(tray_move(0,0,1,0)==0 && tray_count()==1 && tray_group_count(1)==1);
 assert(!strcmp(items[group_index(1,0)].stable,"telegram"));assert(tray_token_index(1,token)==0&&tray_token_index(0,token)==-1);
 cfg_close();cfg_load();assert(tray_group_count(1)==1);
 assert(tray_move(1,0,0,0)==0 && tray_group_count(1)==0 && tray_count()==2);
 assert(!strcmp(items[group_index(0,0)].stable,"telegram"));
 GVariant*r=g_variant_ref_sink(registered());assert(g_variant_n_children(r)==2);g_variant_unref(r);
 g_free(items[1].status);items[1].status=g_strdup("Passive");assert(tray_count()==1);
 remove_at(0);assert(count==1&&tray_count()==0);
 GVariantBuilder props,kids,childprops,emptykids;
 g_variant_builder_init(&props,G_VARIANT_TYPE("a{sv}"));
 g_variant_builder_init(&kids,G_VARIANT_TYPE("av"));
 g_variant_builder_init(&childprops,G_VARIANT_TYPE("a{sv}"));
 g_variant_builder_add(&childprops,"{sv}","label",g_variant_new_string("_Open"));
 g_variant_builder_add(&childprops,"{sv}","children-display",g_variant_new_string("submenu"));
 g_variant_builder_init(&emptykids,G_VARIANT_TYPE("av"));
 g_variant_builder_add(&kids,"v",g_variant_new("(ia{sv}av)",11,&childprops,&emptykids));
 GVariant*root=g_variant_ref_sink(g_variant_new("(ia{sv}av)",0,&props,&kids));
 parse_menu(root);assert(tray_menu_count()==1 && !strcmp(tray_menu_label(0),"Open") && tray_menu_enabled(0) && tray_menu_submenu(0));
 g_variant_unref(root);tray_close();cfg_close();char*dir=g_build_filename(temp_root,"sangui",NULL),*path=g_build_filename(dir,"config.ini",NULL);g_remove(path);g_rmdir(dir);g_rmdir(temp_root);g_free(path);g_free(dir);g_free(temp_root);
 puts("PASS: SNI item registration/dedup/visibility/removal and ARGB pixmap decoding and DBusMenu layout parsing");
}
