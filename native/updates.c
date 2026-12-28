#define _GNU_SOURCE
#include "updates.h"
#include "build_version.h"
#include "update_helper.h"
#include <gio/gio.h>
#include <json-c/json.h>
#include <glib/gstdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <fcntl.h>
#define UPDATE_TAGS 30
#define UPDATE_LIMIT (32u*1024u*1024u)
#define REPO "https://github.com/sw1ftin/sangui/releases/download/"
#define API "https://api.github.com/repos/sw1ftin/sangui/releases?per_page=30"

static GMutex lock;
static int status,count,apply_ready;
static uint64_t revision;
static char tags[UPDATE_TAGS][32],staged[4096],staged_tag[32],staged_sha[65],staged_commit[41],fixture_build[32];
static int cached_kind=-1;

static int valid_tag(const char*t){
 if(!t||*t++!='v')return 0;
 for(int k=0;k<3;k++){
   const char*start=t;while(*t>='0'&&*t<='9')t++;
   if(t==start||t-start>6||(t-start>1&&*start=='0'))return 0;
   if(k<2&&*t++!='.')return 0;
 }
 return !*t;
}
static int path_kind(const char*path,const char*home,int official){
 if(!path||!*path||path[0]!='/')return 0;
 if(!strncmp(path,"/usr/",5)||!strncmp(path,"/opt/",5)||!strncmp(path,"/bin/",5)||!strncmp(path,"/sbin/",6))return 1;
 if(!home||home[0]!='/'||!official)return 0;
 char*expected=g_build_filename(home,".local","bin","sangui",NULL);
 int kind=!strcmp(expected,path)?2:0;g_free(expected);return kind;
}
static int executable_path(char path[4096]){
 ssize_t n=readlink("/proc/self/exe",path,4095);
 if(n<1||n>=4095)return 0;path[n]=0;return 1;
}
static int detected_kind(void){
 char path[4096];if(!executable_path(path))return 0;
 int kind=path_kind(path,g_get_home_dir(),SANGUI_BUILD_OFFICIAL_RELEASE&&valid_tag(SANGUI_BUILD_VERSION));
 // When pacman is available, a local candidate must first pass its bounded ownership check.
 if(kind==2&&access("/usr/bin/pacman",X_OK)==0)return 0;
 return kind;
}
int updates_kind(void){
 int cached=g_atomic_int_get(&cached_kind);if(cached>=0)return cached;
 int detected=detected_kind();g_atomic_int_compare_and_exchange(&cached_kind,-1,detected);return g_atomic_int_get(&cached_kind);
}
static int checked_kind(void){
 char path[4096];if(!executable_path(path))return 0;
 int kind=path_kind(path,g_get_home_dir(),SANGUI_BUILD_OFFICIAL_RELEASE&&valid_tag(SANGUI_BUILD_VERSION));
 if(kind==1||access("/usr/bin/pacman",X_OK))return kind;
 if(access("/usr/bin/timeout",X_OK))return 0;
 const char*argv[]={"/usr/bin/timeout","4","/usr/bin/pacman","-Qoq","--",path,NULL};
 GSubprocessLauncher*launcher=g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE|G_SUBPROCESS_FLAGS_STDERR_PIPE);
 g_subprocess_launcher_setenv(launcher,"LC_ALL","C",TRUE);
 GSubprocess*proc=g_subprocess_launcher_spawnv(launcher,argv,NULL);g_object_unref(launcher);if(!proc)return 0;
 char*out=NULL,*err=NULL;gboolean ok=g_subprocess_communicate_utf8(proc,NULL,NULL,&out,&err,NULL);
 int rc=ok&&g_subprocess_get_if_exited(proc)?g_subprocess_get_exit_status(proc):-1;
 int detected=rc==0&&out&&*out?1:rc==1&&err&&g_str_has_prefix(err,"error: No package owns ")&&kind==2?2:0;
 g_free(out);g_free(err);g_object_unref(proc);return detected;
}
static int exact_string(json_object*v,const char*text){return json_object_is_type(v,json_type_string)&&json_object_get_string_len(v)==(int)strlen(text)&&!strcmp(json_object_get_string(v),text);}
static int valid_asset(json_object*asset,const char*tag,const char*name){
 json_object*n=NULL,*url=NULL;
 if(!json_object_object_get_ex(asset,"name",&n)||!exact_string(n,name))return 0;
 if(!json_object_object_get_ex(asset,"browser_download_url",&url)||!json_object_is_type(url,json_type_string))return 0;
 char expected[256];snprintf(expected,sizeof expected,REPO "%s/%s",tag,name);
 return exact_string(url,expected);
}
static int parse_releases(const char*data,size_t size,char out[UPDATE_TAGS][32]){
 json_tokener*t=json_tokener_new_ex(24);if(!t)return -1;
 json_object*root=json_tokener_parse_ex(t,data,(int)size);
 int ok=json_tokener_get_error(t)==json_tokener_success&&root&&json_object_is_type(root,json_type_array);
 json_tokener_free(t);if(!ok){if(root)json_object_put(root);return -1;}
 int n=0;size_t len=json_object_array_length(root);
 for(size_t i=0;i<len&&i<UPDATE_TAGS;i++){
   json_object*r=json_object_array_get_idx(root,i),*draft=NULL,*tag=NULL,*assets=NULL;
   if(!json_object_object_get_ex(r,"draft",&draft)||!json_object_is_type(draft,json_type_boolean)||json_object_get_boolean(draft))continue;
   if(!json_object_object_get_ex(r,"tag_name",&tag)||!json_object_is_type(tag,json_type_string))continue;
   const char*name=json_object_get_string(tag);if(!valid_tag(name)||strlen(name)>=32||json_object_get_string_len(tag)!=(int)strlen(name))continue;
   if(!json_object_object_get_ex(r,"assets",&assets)||!json_object_is_type(assets,json_type_array))continue;
   char archive[96];snprintf(archive,sizeof archive,"sangui-%s-linux-x86_64.tar.gz",name);
   int have=0,sum=0;
   for(size_t j=0;j<json_object_array_length(assets)&&j<128;j++){json_object*a=json_object_array_get_idx(assets,j);have|=valid_asset(a,name,archive);sum|=valid_asset(a,name,"SHA256SUMS");}
   if(have&&sum){g_strlcpy(out[n++],name,32);}
 }
 json_object_put(root);return n;
}
static GByteArray*fetch(const char*url,size_t max,int seconds,int*offline){
 if(access("/usr/bin/curl",X_OK)){*offline=0;return NULL;}
 char limit[32],time[16];snprintf(limit,sizeof limit,"%zu",max);snprintf(time,sizeof time,"%d",seconds);
 const char*argv[]={"/usr/bin/curl","-q","--silent","--show-error","--fail","--location","--max-redirs","3","--proto","=https","--proto-redir","=https","--connect-timeout","4","--max-time",time,"--max-filesize",limit,"--user-agent","Sangui update check",url,NULL};
 GSubprocess*p=g_subprocess_newv(argv,G_SUBPROCESS_FLAGS_STDOUT_PIPE|G_SUBPROCESS_FLAGS_STDERR_SILENCE,NULL);
 if(!p)return NULL;
 GByteArray*b=g_byte_array_new();GInputStream*stream=g_subprocess_get_stdout_pipe(p);uint8_t buf[16384];gssize n;
 while((n=g_input_stream_read(stream,buf,sizeof buf,NULL,NULL))>0){if((size_t)n>max-b->len){g_subprocess_force_exit(p);n=-1;break;}g_byte_array_append(b,buf,(guint)n);}
 gboolean waited=g_subprocess_wait(p,NULL,NULL);int rc=waited&&g_subprocess_get_if_exited(p)?g_subprocess_get_exit_status(p):-1;g_object_unref(p);
 if(n<0||rc!=0){*offline=rc==5||rc==6||rc==7||rc==28;g_byte_array_unref(b);return NULL;}
 return b;
}
static gpointer check_worker(gpointer unused){
 (void)unused;g_atomic_int_set(&cached_kind,checked_kind());char values[UPDATE_TAGS][32]={{0}};int offline=0;GByteArray*b=fetch(API,1024*1024,12,&offline);
 int n=b?parse_releases((const char*)b->data,b->len,values):-1;if(b)g_byte_array_unref(b);
 g_mutex_lock(&lock);if(n>=0){count=n;memcpy(tags,values,sizeof tags);status=UPDATE_READY;}else status=offline?UPDATE_OFFLINE:UPDATE_ERROR;revision++;g_mutex_unlock(&lock);return NULL;
}
static int checksum_line(const uint8_t*data,size_t n,const char*name,char hex[65]){
 size_t expected=66+strlen(name);if(n==expected+1&&data[n-1]=='\n')n--;
 if(n!=expected||memcmp(data+64,"  ",2)||memcmp(data+66,name,strlen(name)))return 0;
 for(int i=0;i<64;i++){if(!g_ascii_isxdigit(data[i])||g_ascii_isupper(data[i]))return 0;hex[i]=data[i];}hex[64]=0;return 1;
}
static int stage_archive(GByteArray*b,const char*name,const char*sha,char path[4096]){
 if(!b||!b->len)return 0;
 char*actual=g_compute_checksum_for_data(G_CHECKSUM_SHA256,b->data,b->len);int ok=actual&&!strcmp(actual,sha);g_free(actual);if(!ok)return 0;
 char*dir=g_dir_make_tmp("sangui-update-XXXXXX",NULL);if(!dir)return 0;
 char*dest=g_build_filename(dir,name,NULL);int fd=open(dest,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
 if(fd>=0){size_t off=0;while(off<b->len){ssize_t n=write(fd,b->data+off,b->len-off);if(n<=0)break;off+=(size_t)n;}ok=off==b->len&&fsync(fd)==0; if(close(fd))ok=0;}else ok=0;
 if(ok&&strlen(dest)<4096)g_strlcpy(path,dest,4096);else{ok=0;unlink(dest);g_rmdir(dir);}
 g_free(dest);g_free(dir);return ok;
}
static int commit_sha(const uint8_t*data,size_t size,char out[41]){
 json_tokener*t=json_tokener_new_ex(24);if(!t)return 0;
 json_object*r=json_tokener_parse_ex(t,(const char*)data,(int)size),*sha=NULL;
 int ok=json_tokener_get_error(t)==json_tokener_success&&r&&json_object_is_type(r,json_type_object)&&json_object_object_get_ex(r,"sha",&sha)&&json_object_is_type(sha,json_type_string)&&json_object_get_string_len(sha)==40;
 if(ok){const char*v=json_object_get_string(sha);for(int i=0;i<40;i++)if(!(v[i]>='0'&&v[i]<='9')&&!(v[i]>='a'&&v[i]<='f'))ok=0;if(ok){memcpy(out,v,40);out[40]=0;}}
 if(r)json_object_put(r);json_tokener_free(t);return ok;
}
struct staged_release {char path[4096],tag[32],sha[65],commit[41];};
static int run_verified_helper(const struct staged_release*release){
 if(!SANGUI_BUILD_OFFICIAL_RELEASE||!valid_tag(SANGUI_BUILD_VERSION)||checked_kind()!=2||access("/usr/bin/python3",X_OK))return 0;
 char*path=g_build_filename(g_get_home_dir(),".local","lib","sangui","sangui-update-apply",NULL);
 int fd=update_helper_fd(path,SANGUI_UPDATE_HELPER_SHA256);g_free(path);if(fd<0)return 0;
 GSubprocessLauncher*l=g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_SILENCE|G_SUBPROCESS_FLAGS_STDERR_SILENCE);
 g_subprocess_launcher_take_fd(l,fd,3);
 const char*check[]={"/usr/bin/python3","-I","/proc/self/fd/3","check","--tag",SANGUI_BUILD_VERSION,NULL};
 const char*apply[]={"/usr/bin/python3","-I","/proc/self/fd/3","apply","--archive",release?release->path:"","--sha256",release?release->sha:"","--tag",release?release->tag:"","--commit",release?release->commit:"","--current-tag",SANGUI_BUILD_VERSION,NULL};
 GSubprocess*p=g_subprocess_launcher_spawnv(l,release?apply:check,NULL);g_object_unref(l);if(!p)return 0;
 int ok=g_subprocess_wait_check(p,NULL,NULL);g_object_unref(p);return ok;
}
static gpointer apply_worker(gpointer data){
 struct staged_release*r=data;
 int ok=run_verified_helper(NULL)&&run_verified_helper(r);
 g_mutex_lock(&lock);status=ok?UPDATE_APPLIED:UPDATE_APPLY_FAILED;apply_ready=0;revision++;g_mutex_unlock(&lock);g_free(r);return NULL;
}
static int updates_apply(void){
 g_mutex_lock(&lock);
 if(status!=UPDATE_STAGED||!apply_ready||!staged[0]||!staged_sha[0]||!staged_commit[0]){g_mutex_unlock(&lock);return 0;}
 struct staged_release*r=g_new0(struct staged_release,1);
 g_strlcpy(r->path,staged,sizeof r->path);g_strlcpy(r->tag,staged_tag,sizeof r->tag);g_strlcpy(r->sha,staged_sha,sizeof r->sha);g_strlcpy(r->commit,staged_commit,sizeof r->commit);
 status=UPDATE_APPLYING;revision++;GThread*t=g_thread_new("sangui-apply",apply_worker,r);g_thread_unref(t);g_mutex_unlock(&lock);return 1;
}
static gpointer stage_worker(gpointer raw){
 char*tag=raw;char name[96],url[256],sha[65],commit[41],path[4096]={0};int offline=0;
 snprintf(name,sizeof name,"sangui-%s-linux-x86_64.tar.gz",tag);snprintf(url,sizeof url,REPO "%s/SHA256SUMS",tag);
 GByteArray*sum=fetch(url,4096,12,&offline);int ok=sum&&checksum_line(sum->data,sum->len,name,sha);if(sum)g_byte_array_unref(sum);
 if(ok){snprintf(url,sizeof url,"https://api.github.com/repos/sw1ftin/sangui/commits/%s",tag);GByteArray*b=fetch(url,1024*1024,12,&offline);ok=b&&commit_sha(b->data,b->len,commit);if(b)g_byte_array_unref(b);}
 if(ok){snprintf(url,sizeof url,REPO "%s/%s",tag,name);GByteArray*b=fetch(url,UPDATE_LIMIT,90,&offline);ok=b&&stage_archive(b,name,sha,path);if(b)g_byte_array_unref(b);}
 int ready=ok&&run_verified_helper(NULL);
 g_mutex_lock(&lock);apply_ready=ready;if(ok){g_strlcpy(staged,path,sizeof staged);g_strlcpy(staged_tag,tag,sizeof staged_tag);g_strlcpy(staged_sha,sha,sizeof staged_sha);g_strlcpy(staged_commit,commit,sizeof staged_commit);status=UPDATE_STAGED;}else status=offline?UPDATE_OFFLINE:UPDATE_ERROR;revision++;g_mutex_unlock(&lock);g_free(tag);return NULL;
}
int updates_status(void){g_mutex_lock(&lock);int s=status;g_mutex_unlock(&lock);return s;}
int updates_busy(void){int s=updates_status();return s==UPDATE_CHECKING||s==UPDATE_DOWNLOADING||s==UPDATE_APPLYING;}
uint64_t updates_revision(void){g_mutex_lock(&lock);uint64_t r=revision;g_mutex_unlock(&lock);return r;}
void updates_check(void){g_mutex_lock(&lock);if(status!=UPDATE_CHECKING&&status!=UPDATE_DOWNLOADING&&status!=UPDATE_APPLYING&&status!=UPDATE_APPLIED){status=UPDATE_CHECKING;apply_ready=0;revision++;GThread*t=g_thread_new("sangui-check",check_worker,NULL);g_thread_unref(t);}g_mutex_unlock(&lock);}
int updates_stage(const char*tag){
 if(updates_kind()!=2||!valid_tag(tag))return 0;
 g_mutex_lock(&lock);int found=0;if(status==UPDATE_READY)for(int i=0;i<count;i++)if(!strcmp(tag,tags[i]))found=1;
 if(found){status=UPDATE_DOWNLOADING;revision++;GThread*t=g_thread_new("sangui-download",stage_worker,g_strdup(tag));g_thread_unref(t);}g_mutex_unlock(&lock);return found;
}
int32_t sangui_shm_update_status(void){return updates_status();}
int32_t sangui_shm_update_kind(void){return updates_kind();}
int32_t sangui_shm_update_apply_ready(void){g_mutex_lock(&lock);int ready=apply_ready;g_mutex_unlock(&lock);return ready;}
int32_t sangui_shm_update_count(void){g_mutex_lock(&lock);int n=count;g_mutex_unlock(&lock);return n;}
int32_t sangui_shm_update_text(int32_t kind,int32_t i,uint8_t*out,uint64_t cap){
 g_mutex_lock(&lock);const char*t=kind==0?(*fixture_build?fixture_build:valid_tag(SANGUI_BUILD_VERSION)?SANGUI_BUILD_VERSION:""):kind==1&&i>=0&&i<count?tags[i]:kind==2?staged:kind==3?staged_tag:kind==4?staged_sha:kind==5?staged_commit:"";
 size_t n=strlen(t);if(n>cap)n=0;if(n)memcpy(out,t,n);g_mutex_unlock(&lock);return (int32_t)n;
}
int32_t sangui_shm_update_request(int32_t action,const uint8_t*tag,uint64_t n){
 if(action==1){updates_check();return 1;}
 if(action==3)return updates_apply();
 if(action!=2||n>=32||!tag||memchr(tag,0,n))return 0;
 char value[32];memcpy(value,tag,n);value[n]=0;return updates_stage(value);
}

void updates_fixture(int state){
 g_mutex_lock(&lock);
 if(state<1||state>11){g_mutex_unlock(&lock);return;}
 g_atomic_int_set(&cached_kind,state==7?0:state==1?1:2);status=state==7?UPDATE_READY:state==8?UPDATE_STAGED:state>=9?state-2:state==1?UPDATE_READY:state-1;apply_ready=state==8;
 g_strlcpy(fixture_build,state==7?"":"v0.0.1",sizeof fixture_build);
 g_strlcpy(tags[0],"v0.0.2",32);g_strlcpy(staged_tag,"v0.0.2",32);count=1;g_strlcpy(staged,"/tmp/sangui-update-example/sangui-v0.0.2-linux-x86_64.tar.gz",sizeof staged);
 revision++;g_mutex_unlock(&lock);
}
