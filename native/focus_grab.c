/* Protocol copyright © 2024 outfoxxed. BSD-3-Clause; see THIRD_PARTY_NOTICES.md. */
#include "focus_grab.h"
#include <stddef.h>

static const struct wl_interface grab_interface;
static const struct wl_interface *create_types[]={&grab_interface};
static const struct wl_interface *surface_types[]={&wl_surface_interface};
static const struct wl_message manager_requests[]={{"create_grab","n",create_types},{"destroy","",NULL}};
static const struct wl_message grab_requests[]={{"add_surface","o",surface_types},{"remove_surface","o",surface_types},{"commit","",NULL},{"destroy","",NULL}};
static const struct wl_message grab_events[]={{"cleared","",NULL}};
const struct wl_interface sangui_focus_manager_interface={"hyprland_focus_grab_manager_v1",1,2,manager_requests,0,NULL};
static const struct wl_interface grab_interface={"hyprland_focus_grab_v1",1,4,grab_requests,1,grab_events};
struct wl_proxy *focus_grab_start(struct wl_proxy *manager,struct wl_surface *surface,void (*cleared)(void*,struct wl_proxy*),void *data){
 struct wl_proxy*g=wl_proxy_marshal_flags(manager,0,&grab_interface,1,0,NULL);if(!g)return NULL;
 /* Listener lives as long as a grab; all instances share the same callback. */
 static void (*listener[1])(void);listener[0]=(void(*)(void))cleared;
 if(wl_proxy_add_listener(g,listener,data)<0){focus_grab_destroy(g);return NULL;}
 wl_proxy_marshal_flags(g,0,NULL,1,0,surface);wl_proxy_marshal_flags(g,2,NULL,1,0);return g;
}
void focus_grab_destroy(struct wl_proxy *g){if(g)wl_proxy_marshal_flags(g,3,NULL,1,WL_MARSHAL_FLAG_DESTROY);}
void focus_manager_destroy(struct wl_proxy *m){if(m)wl_proxy_marshal_flags(m,1,NULL,1,WL_MARSHAL_FLAG_DESTROY);}
