#include "taskbar.h"
#include "config.h"
#include "ipc.h"
#include "icons.h"
#include <gio/gdesktopappinfo.h>
#include <stdio.h>
#include <string.h>

typedef struct {
 char key[TASKBAR_KEY], id[256], name[256], class_name[128];
 int pinned;
 GIcon *icon;
 uint64_t token;
} Task;
static Task *items[TASKBAR_LIMIT];
static int count;
static unsigned revision,view_revision;
static int32_t view_indices[TASKBAR_LIMIT],view_info[TASKBAR_LIMIT*5],view_members[64],client_group[64];
static int view_count;
static gboolean view_invalid=TRUE;
static uint64_t token_serial;
static gboolean invalid=TRUE,separate_preview;
static GHashTable *classes;

static const char*settings_id="sangui.settings.desktop",*hub_id="sangui.agent-hub.desktop";
static gboolean internal_settings(const char*id){return id&&!strcmp(id,settings_id);}
static gboolean internal_hub(const char*id){return id&&!strcmp(id,hub_id);}
static gboolean internal_app(const char*id){return internal_settings(id)||internal_hub(id);}
static const char*desktop_id(const char*class_name){
 if(class_name&&(!strcmp(class_name,"sangui.settings")||internal_settings(class_name)))return settings_id;
 if(class_name&&(!strcmp(class_name,"sangui.agent-hub")||internal_hub(class_name)))return hub_id;
 if(!class_name||!*class_name||strlen(class_name)>128||strchr(class_name,'/')||!g_utf8_validate(class_name,-1,NULL))return "";
 if(!classes)classes=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
 char*fold=g_utf8_casefold(class_name,-1);
 const char*known=g_hash_table_lookup(classes,fold);
 if(known){g_free(fold);return known;}
 char*id=g_str_has_suffix(class_name,".desktop")?g_strdup(class_name):g_strconcat(class_name,".desktop",NULL);
 GDesktopAppInfo*a=g_desktop_app_info_new(id);g_free(id);id=NULL;
 if(a){id=g_strdup(g_app_info_get_id(G_APP_INFO(a)));g_object_unref(a);}
 if(!id){
   GList*apps=g_app_info_get_all();int matches=0;
   for(GList*l=apps;l;l=l->next){
     GAppInfo*app=l->data;if(!G_IS_DESKTOP_APP_INFO(app))continue;
     const char*aid=g_app_info_get_id(app),*wc=g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(app));
     if(!cfg_valid_desktop_id(aid))continue;
     char*f=g_utf8_casefold(aid,-1);f[strlen(f)-8]=0;
     char*w=wc?g_utf8_casefold(wc,-1):NULL;
     if(!strcmp(f,fold)||(w&&!strcmp(w,fold))){matches++;g_free(id);id=g_strdup(aid);}
     g_free(f);g_free(w);
   }
   g_list_free_full(apps,g_object_unref);if(matches!=1)g_clear_pointer(&id,g_free);
 }
 if(!id||!cfg_valid_desktop_id(id)){g_free(id);id=g_strdup("");}
 g_hash_table_insert(classes,fold,id);return id;
}
/* Resolve exact strings and own native icons; grouping/order decisions are Blood. */
static int key_code(GHashTable*keys,const char*key){
 gpointer v=g_hash_table_lookup(keys,key);if(v)return GPOINTER_TO_INT(v);
 int code=g_hash_table_size(keys)+1;g_hash_table_insert(keys,g_strdup(key),GINT_TO_POINTER(code));return code;
}
static Task* make_task(const char*key,const char*id,const char*cl,int pinned,uint64_t token){
 Task*t=g_new0(Task,1);t->token=token;t->pinned=pinned;
 snprintf(t->key,sizeof t->key,"%s",key);snprintf(t->id,sizeof t->id,"%s",id);snprintf(t->class_name,sizeof t->class_name,"%s",cl);
 GDesktopAppInfo*a=*id?g_desktop_app_info_new(id):NULL;
 char*name=cfg_shortcut_field(id,0);snprintf(t->name,sizeof t->name,"%s",name?name:a?g_app_info_get_display_name(G_APP_INFO(a)):internal_settings(id)?"Sangui Settings":internal_hub(id)?"Sangui Agent Hub":*cl?cl:*id?id:"Window");g_free(name);
 t->icon=icon_override(id);
 if(a){GIcon*icon=g_app_info_get_icon(G_APP_INFO(a));if(icon&&!t->icon)t->icon=g_object_ref(icon);g_object_unref(a);}
 return t;
}
static void task_free(Task*t){if(t->icon)g_object_unref(t->icon);g_free(t);}
static void refresh(void){
 unsigned rev=ipc_task_revision();if(!invalid&&revision==rev)return;
 invalid=FALSE;revision=rev;view_invalid=TRUE;
 struct candidate {char *key;const char *id,*cl;} c[TASKBAR_LIMIT];
 int32_t keys[TASKBAR_LIMIT],members[TASKBAR_LIMIT],old_keys[TASKBAR_LIMIT],first[TASKBAR_LIMIT],assigned[TASKBAR_LIMIT];
 uint64_t tokens[TASKBAR_LIMIT],old_tokens[TASKBAR_LIMIT];
 GHashTable*intern=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
 for(int i=0;i<count;i++){old_keys[i]=key_code(intern,items[i]->key);old_tokens[i]=items[i]->token;}
 char**pins=cfg_pins();int n=0;gboolean pin_seen[2*TASKBAR_LIMIT+1]={0};
 for(int i=0;pins&&pins[i]&&n<64;i++){
   if(!cfg_valid_desktop_id(pins[i]))continue;
   GDesktopAppInfo*a=g_desktop_app_info_new(pins[i]);if(!a&&!internal_app(pins[i]))continue;if(a)g_object_unref(a);
   char*key=g_strdup_printf("app:%s",pins[i]);int code=key_code(intern,key);
   if(pin_seen[code]){g_free(key);continue;}pin_seen[code]=TRUE;
   c[n]=(struct candidate){key,pins[i],""};keys[n]=code;members[n++]=-1;
 }
 for(int i=0;i<ipc_task_count()&&n<TASKBAR_LIMIT;i++){
   const char*id=desktop_id(ipc_task_initial_class(i));if(!*id)id=desktop_id(ipc_task_class(i));
   char*key=*id&&!separate_preview?g_strdup_printf("app:%s",id):g_strdup_printf("window:%s",ipc_task_address(i));
   c[n]=(struct candidate){key,id,ipc_task_class(i)};keys[n]=key_code(intern,key);members[n++]=i;
 }
 int groups=sangui_shm_taskbar_group_policy(keys,n,members,n,old_keys,count,old_tokens,count,token_serial,first,TASKBAR_LIMIT,assigned,TASKBAR_LIMIT,tokens,TASKBAR_LIMIT);
 for(int i=0;i<count;i++)task_free(items[i]);memset(items,0,sizeof items);memset(client_group,-1,sizeof client_group);count=0;
 if(groups>=0){
   for(int i=0;i<groups;i++){int j=first[i];items[i]=make_task(c[j].key,c[j].id,c[j].cl,members[j]<0,tokens[i]);}
   for(int i=0;i<n;i++)if(members[i]>=0)client_group[members[i]]=assigned[i];
   count=groups;token_serial+=groups;
 }else invalid=TRUE;
 for(int i=0;i<n;i++)g_free(c[i].key);
 g_hash_table_destroy(intern);g_strfreev(pins);
}
void taskbar_clear(void){for(int i=0;i<count;i++)task_free(items[i]);count=0;memset(items,0,sizeof items);if(classes)g_hash_table_destroy(classes);classes=NULL;invalid=TRUE;view_invalid=TRUE;separate_preview=FALSE;}
void taskbar_invalidate(void){invalid=TRUE;if(classes)g_hash_table_remove_all(classes);}
void taskbar_preview_separate(void){separate_preview=TRUE;invalid=TRUE;}
static void view_refresh(void){
 refresh();unsigned v=ipc_view_revision();if(!view_invalid&&view_revision==v)return;
 view_revision=v;view_invalid=FALSE;int32_t pins[TASKBAR_LIMIT],flags[64];int n=ipc_task_count();
 for(int i=0;i<count;i++)pins[i]=items[i]->pinned;
 for(int i=0;i<n;i++)flags[i]=ipc_task_on_output(i)|(ipc_task_active_on_output(i)?2:0)|(ipc_task_urgent(i)?4:0);
 int projected=sangui_shm_taskbar_project(pins,count,client_group,n,flags,n,view_indices,TASKBAR_LIMIT,view_info,TASKBAR_LIMIT*5,view_members,64);
 view_count=projected<0?0:projected;
}
static int view_index(int i){view_refresh();return i>=0&&i<view_count?view_indices[i]:-1;}
static Task*at(int i){int j=view_index(i);return j>=0?items[j]:NULL;}
static const int32_t*local(int i){int j=view_index(i);return j>=0?&view_info[j*5]:NULL;}
static int local_member(int i,int j){const int32_t*v=local(i);return v&&j>=0&&j<v[1]?view_members[v[0]+j]:-1;}
int taskbar_count(void){view_refresh();return view_count;}
const char*taskbar_key(int i){Task*t=at(i);return t?t->key:"";}
const char*taskbar_id(int i){Task*t=at(i);return t?t->id:"";}
const char*taskbar_name(int i){Task*t=at(i);return t?t->name:"";}
const char*taskbar_title(int i){const int32_t*v=local(i);int m=v?v[2]:-1;if(m<0)m=local_member(i,0);return m>=0?ipc_task_title(m):taskbar_name(i);}
const char*taskbar_address(int i,int j){int m=local_member(i,j);return m>=0?ipc_task_address(m):"";}
const char*taskbar_member_title(int i,int j){int m=local_member(i,j);return m>=0?ipc_task_title(m):"";}
int taskbar_windows(int i){const int32_t*v=local(i);return v?v[1]:0;}
int taskbar_active(int i){const int32_t*v=local(i);return v&&v[2]>=0;}
int taskbar_attention(int i){const int32_t*v=local(i);return v?v[4]:0;}
int taskbar_pinned(int i){Task*t=at(i);return t&&t->pinned;}
int taskbar_find(const char*key){view_refresh();for(int i=0;i<view_count;i++)if(!strcmp(key,items[view_indices[i]]->key))return i;return -1;}
static int canonical_find(const char*key){refresh();for(int i=0;i<count;i++)if(!strcmp(key,items[i]->key))return i;return -1;}
uint64_t taskbar_token(int i){Task*t=at(i);return t?t->token:0;}
int taskbar_move(const char*source,const char*target){
 if(taskbar_find(source)<0||taskbar_find(target)<0)return -1;
 int from=canonical_find(source),to=canonical_find(target);if(from<0||to<0||from==to)return -1;
 int32_t perm[TASKBAR_LIMIT],inverse[TASKBAR_LIMIT];Task*order[TASKBAR_LIMIT];
 if(sangui_shm_taskbar_permutation(count,from,to,perm,TASKBAR_LIMIT)!=count)return -1;
 for(int i=0;i<count;i++){order[i]=items[perm[i]];inverse[perm[i]]=i;}
 memcpy(items,order,count*sizeof *items);for(int i=0;i<ipc_task_count();i++)client_group[i]=inverse[client_group[i]];view_invalid=TRUE;
 const char*ids[128];int n=0;for(int i=0;i<count;i++)if(items[i]->pinned)ids[n++]=items[i]->id;
 return n?cfg_order_pins(ids,n):0;
}
int taskbar_launch(const char*id){
 if(!cfg_valid_desktop_id(id))return -1;
 if(internal_app(id)){char*argv[]={"/proc/self/exe",internal_hub(id)?"agent-hub-window":"settings",NULL};return g_spawn_async(NULL,argv,NULL,0,NULL,NULL,NULL,NULL)?0:-1;}
 char*command=cfg_shortcut_field(id,2);
 if(command){char**argv=NULL;int n=0;GError*err=NULL;gboolean ok=g_shell_parse_argv(command,&n,&argv,&err)&&n>0&&g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH,NULL,NULL,NULL,&err);g_strfreev(argv);g_free(command);if(err){fprintf(stderr,"sangui: %s\n",err->message);g_error_free(err);}return ok?0:-1;}
 GDesktopAppInfo*a=g_desktop_app_info_new(id);if(!a)return -1;
 GAppLaunchContext*ctx=g_app_launch_context_new();GError*err=NULL;gboolean ok=g_app_info_launch(G_APP_INFO(a),NULL,ctx,&err);g_object_unref(ctx);g_object_unref(a);
 if(err){fprintf(stderr,"sangui: %s\n",err->message);g_error_free(err);}return ok?0:-1;
}
int taskbar_activate(const char*key){
 int i=taskbar_find(key);const int32_t*v=local(i);if(!v)return -1;
 int member=v[3];return member==-1?taskbar_launch(taskbar_id(i)):member==-2?0:ipc_task_focus_address(ipc_task_address(member));
}
int taskbar_draw_icon(cairo_t*cr,int i,int x,int y,int size){
 Task*t=at(i);if(!t)return 0;int ok=icon_draw(cr,t->icon,x,y,size);
 return ok?ok:icon_class(cr,t->class_name,x,y,size);
}
