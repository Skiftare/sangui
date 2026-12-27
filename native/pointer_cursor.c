#include "pointer_cursor.h"
#include <stdlib.h>
#include <string.h>

/* Cursor-shape protocol copyright 2018 The Chromium Authors, 2023 Simon Ser.
 * See THIRD_PARTY_NOTICES.md. */
static const struct wl_interface cursor_device;
static const struct wl_interface*pointer_types[]={&cursor_device,&wl_pointer_interface};
static const struct wl_interface*tablet_types[]={&cursor_device,NULL};
static const struct wl_message manager_requests[]={{"destroy","",NULL},{"get_pointer","no",pointer_types},{"get_tablet_tool_v2","no",tablet_types}};
static const struct wl_message device_requests[]={{"destroy","",NULL},{"set_shape","uu",NULL}};
static const struct wl_interface cursor_manager={"wp_cursor_shape_manager_v1",1,3,manager_requests,0,NULL};
static const struct wl_interface cursor_device={"wp_cursor_shape_device_v1",1,2,device_requests,0,NULL};
void pointer_cursor_bind(struct pointer_cursor*c,struct wl_registry*r,uint32_t name,uint32_t version){
 if(!c->manager&&version){c->manager=wl_registry_bind(r,name,&cursor_manager,1);c->last_serial=0;}
}
void pointer_cursor_leave(struct pointer_cursor*c){c->serial=0;c->last_serial=0;}
void pointer_cursor_detach(struct pointer_cursor*c){
 if(c->device){wl_proxy_marshal_flags(c->device,0,NULL,1,WL_MARSHAL_FLAG_DESTROY);c->device=NULL;}
 pointer_cursor_leave(c);
}
void pointer_cursor_destroy(struct pointer_cursor*c){
 pointer_cursor_detach(c);
 if(c->surface)wl_surface_destroy(c->surface);
 if(c->theme)wl_cursor_theme_destroy(c->theme);
 if(c->manager)wl_proxy_marshal_flags(c->manager,0,NULL,1,WL_MARSHAL_FLAG_DESTROY);
 memset(c,0,sizeof *c);
}
static const char*shape_name(int role){
 switch(role){
 case POINTER_HAND:return "pointer";case POINTER_CROSSHAIR:return "crosshair";case POINTER_TEXT:return "text";
 case POINTER_GRAB:return "grab";case POINTER_GRABBING:return "grabbing";
 case POINTER_E:return "e-resize";case POINTER_N:return "n-resize";case POINTER_NE:return "ne-resize";case POINTER_NW:return "nw-resize";
 case POINTER_S:return "s-resize";case POINTER_SE:return "se-resize";case POINTER_SW:return "sw-resize";case POINTER_W:return "w-resize";
 default:return "default";
 }
}
static const char*legacy_name(int role){
 switch(role){
 case POINTER_HAND:return "hand2";case POINTER_CROSSHAIR:return "crosshair";case POINTER_TEXT:return "xterm";
 case POINTER_GRAB:case POINTER_GRABBING:return "fleur";
 case POINTER_E:return "right_side";case POINTER_N:return "top_side";case POINTER_NE:return "top_right_corner";case POINTER_NW:return "top_left_corner";
 case POINTER_S:return "bottom_side";case POINTER_SE:return "bottom_right_corner";case POINTER_SW:return "bottom_left_corner";case POINTER_W:return "left_side";
 default:return "left_ptr";
 }
}
void pointer_cursor_update(struct pointer_cursor*c,struct wl_compositor*compositor,struct wl_shm*shm,struct wl_pointer*p,int role,int scale){
 if(!p||!c->serial)return;
 if(scale<1||scale>8)scale=1;
 if(c->last_serial==c->serial&&c->shape==role&&c->scale==scale)return;
 c->last_serial=c->serial;c->shape=role;c->scale=scale;
 if(c->manager&&!c->device)c->device=wl_proxy_marshal_flags(c->manager,1,&cursor_device,1,0,NULL,p);
 if(c->device){wl_proxy_marshal_flags(c->device,1,NULL,1,0,c->serial,(uint32_t)role);return;}
 if(!shm||!compositor)return;
 if(c->theme_scale!=scale){
   if(c->theme)wl_cursor_theme_destroy(c->theme);
   int size=24;const char*value=getenv("XCURSOR_SIZE");if(value){char*end=NULL;long n=strtol(value,&end,10);if(end&&!*end&&n>=12&&n<=96)size=n;}
   const char*theme=getenv("XCURSOR_THEME");c->theme=wl_cursor_theme_load(theme,size*scale,shm);if(!c->theme&&theme)c->theme=wl_cursor_theme_load(NULL,size*scale,shm);
   c->theme_scale=scale;
 }
 if(!c->theme)return;
 struct wl_cursor*image=wl_cursor_theme_get_cursor(c->theme,shape_name(role));
 if(!image)image=wl_cursor_theme_get_cursor(c->theme,legacy_name(role));
 if(!image)image=wl_cursor_theme_get_cursor(c->theme,"left_ptr");
 if(!image||!image->image_count)return;
 struct wl_cursor_image*i=image->images[0];struct wl_buffer*b=wl_cursor_image_get_buffer(i);if(!b)return;
 if(!c->surface)c->surface=wl_compositor_create_surface(compositor);
 if(!c->surface)return;
 wl_pointer_set_cursor(p,c->serial,c->surface,i->hotspot_x/scale,i->hotspot_y/scale);
 wl_surface_set_buffer_scale(c->surface,scale);wl_surface_attach(c->surface,b,0,0);
 wl_surface_damage(c->surface,0,0,(i->width+scale-1)/scale,(i->height+scale-1)/scale);wl_surface_commit(c->surface);
}
