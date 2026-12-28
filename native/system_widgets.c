#define _POSIX_C_SOURCE 200809L
#include "system_widgets.h"
#include "service_policy.h"
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

bool widget_parse_cpu(const char *text,uint64_t *total,uint64_t *idle) {
    uint64_t out[2];if(!text||!total||!idle||!sangui_shm_service_parse_cpu((const uint8_t*)text,strlen(text),out,2))return false;
    *total=out[0];*idle=out[1];return true;
}
bool widget_parse_memory(const char *text,uint64_t *total,uint64_t *available) {
    uint64_t out[2];if(!text||!total||!available||!sangui_shm_service_parse_memory((const uint8_t*)text,strlen(text),out,2))return false;
    *total=out[0];*available=out[1];return true;
}
bool widget_parse_network(const char *text,uint64_t *rx,uint64_t *tx) {
    uint64_t out[2];if(!text||!rx||!tx||!sangui_shm_service_parse_network((const uint8_t*)text,strlen(text),out,2))return false;
    *rx=out[0];*tx=out[1];return true;
}
bool widget_parse_gpu(const char *text,uint64_t *busy) {
    if(!text||!busy)return false;int n=sangui_shm_service_parse_gpu((const uint8_t*)text,strlen(text));
    if(n<0)return false;*busy=(uint64_t)n;return true;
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
