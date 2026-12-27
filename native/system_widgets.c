#define _POSIX_C_SOURCE 200809L
#include "system_widgets.h"
#include <inttypes.h>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

static bool add(uint64_t *total,uint64_t n) {
    if (UINT64_MAX-*total<n) return false;
    *total+=n;return true;
}
bool widget_parse_cpu(const char *text,uint64_t *total,uint64_t *idle) {
    if (strncmp(text,"cpu ",4)!=0) return false;
    uint64_t v[8]={0};
    int n=sscanf(text,"cpu %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64
        " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64,
        &v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6],&v[7]);
    if(n<4) return false;
    *total=0;*idle=v[3];
    for(int i=0;i<n;i++) if(!add(total,v[i])) return false;
    return add(idle,v[4])&&*idle<=*total;
}
bool widget_parse_memory(const char *text,uint64_t *total,uint64_t *available) {
    bool got_total=false,got_avail=false;
    for(const char *line=text;*line;) {
        if(sscanf(line,"MemTotal: %" SCNu64 " kB",total)==1) got_total=true;
        if(sscanf(line,"MemAvailable: %" SCNu64 " kB",available)==1) got_avail=true;
        const char *next=strchr(line,'\n');if(!next) break;line=next+1;
    }
    return got_total&&got_avail&&*total>0&&*available<=*total;
}
bool widget_parse_network(const char *text,uint64_t *rx,uint64_t *tx) {
    bool got=false;*rx=0;*tx=0;
    for(const char *line=text;*line;) {
        const char *end=strchr(line,'\n');if(!end) end=line+strlen(line);
        const char *colon=memchr(line,':',(size_t)(end-line));
        if(colon) {
            const char *name=line;while(*name==' '||*name=='\t')name++;
            if(!(colon-name==2&&memcmp(name,"lo",2)==0)) {
                uint64_t v[9]={0};int used=0;
                int n=sscanf(colon+1,"%" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64
                    " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64 "%n",
                    &v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6],&v[7],&v[8],&used);
                if(n!=9||colon+1+used>end||!add(rx,v[0])||!add(tx,v[8]))return false;
                got=true;
            }
        }
        if(!*end) break;
        line=end+1;
    }
    return got;
}
bool widget_parse_gpu(const char *text,uint64_t *busy) {
    unsigned n=0;int used=0;
    if(sscanf(text,"%u%n",&n,&used)!=1||n>100)return false;
    while(text[used]&&isspace((unsigned char)text[used]))used++;
    if(text[used])return false;
    *busy=n;return true;
}
static bool read_bounded(const char *path,char *buf,size_t cap,bool first_only) {
    FILE *f=fopen(path,"r");if(!f)return false;
    bool ok;
    if(first_only)ok=fgets(buf,(int)cap,f)!=NULL;
    else {
        size_t n=fread(buf,1,cap-1,f);buf[n]='\0';
        ok=!ferror(f)&&(n<cap-1||feof(f));
    }
    fclose(f);return ok;
}
int32_t sangui_shm_widget_sample(int32_t mask,uint64_t now,uint64_t *out,uint64_t len) {
    static uint64_t cache[WIDGET_RAW_COUNT];
    static int32_t active,valid;
    static int gpu_card=-1;
    if(!out||len<WIDGET_RAW_COUNT)return 0;
    mask&=WIDGET_CPU|WIDGET_MEMORY|WIDGET_DISK|WIDGET_NETWORK|WIDGET_GPU;
    if(!(mask&WIDGET_GPU))gpu_card=-1;
    if(!mask) {active=0;valid=0;memset(out,0,sizeof cache);return 0;}
    if(mask==active&&now>=cache[WIDGET_SAMPLE_MS]&&now-cache[WIDGET_SAMPLE_MS]<1000) {
        memcpy(out,cache,sizeof cache);return valid;
    }
    active=mask;valid=0;memset(cache,0,sizeof cache);
    // One bounded read per enabled metric, shared across every bar.
    char buf[16384];
    if((mask&WIDGET_CPU)&&read_bounded("/proc/stat",buf,sizeof buf,true)&&
        widget_parse_cpu(buf,&cache[WIDGET_TOTAL],&cache[WIDGET_IDLE]))valid|=WIDGET_CPU;
    if((mask&WIDGET_MEMORY)&&read_bounded("/proc/meminfo",buf,sizeof buf,false)&&
        widget_parse_memory(buf,&cache[WIDGET_MEM_TOTAL],&cache[WIDGET_MEM_AVAILABLE]))valid|=WIDGET_MEMORY;
    if(mask&WIDGET_DISK) {
        struct statvfs v;if(statvfs("/",&v)==0&&v.f_blocks>0&&v.f_bavail<=v.f_blocks) {
            cache[WIDGET_DISK_TOTAL]=v.f_blocks;
            cache[WIDGET_DISK_AVAILABLE]=v.f_bavail;
            valid|=WIDGET_DISK;
        }
    }
    if((mask&WIDGET_NETWORK)&&read_bounded("/proc/net/dev",buf,sizeof buf,false)&&
        widget_parse_network(buf,&cache[WIDGET_RX],&cache[WIDGET_TX]))valid|=WIDGET_NETWORK;
    if(mask&WIDGET_GPU) {
        char file[96];
        // Discover up to sixteen DRM devices once per enable, then read one sensor.
        // -2 records that no compatible sensor exists until this widget is re-enabled.
        if(gpu_card==-1) {
            gpu_card=-2;
            for(int i=0;i<16;i++){
                snprintf(file,sizeof file,"/sys/class/drm/card%d/device/gpu_busy_percent",i);
                if(read_bounded(file,buf,sizeof buf,true)&&widget_parse_gpu(buf,&cache[WIDGET_GPU_BUSY])){
                    gpu_card=i;valid|=WIDGET_GPU;break;
                }
            }
        } else if(gpu_card>=0) {
            snprintf(file,sizeof file,"/sys/class/drm/card%d/device/gpu_busy_percent",gpu_card);
            if(read_bounded(file,buf,sizeof buf,true)&&widget_parse_gpu(buf,&cache[WIDGET_GPU_BUSY]))valid|=WIDGET_GPU;
            else gpu_card=-1;
        }
    }
    cache[WIDGET_SAMPLE_MS]=now;
    memcpy(out,cache,sizeof cache);return valid;
}
