#include "../native/system_widgets.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    uint64_t total=0,idle=0,memory=0,available=0,rx=0,tx=0;
    assert(widget_parse_cpu("cpu  10 2 3 40 5 6 7 8 100 200\ncpu0 0", &total,&idle));
    assert(total==81 && idle==45);
    assert(!widget_parse_cpu("cpu0 1 2 3 4",&total,&idle));
    assert(!widget_parse_cpu("cpu  1 2 3\n",&total,&idle));
    assert(widget_parse_memory("MemTotal: 1000 kB\nMemFree: 100 kB\nMemAvailable: 600 kB\n", &memory,&available));
    assert(memory==1000 && available==600);
    assert(!widget_parse_memory("MemTotal: 1000 kB\nMemAvailable: 1001 kB\n",&memory,&available));
    assert(!widget_parse_memory("MemTotal: 1000 kB\n",&memory,&available));
    assert(widget_parse_network("lo: 600 0 0 0 0 0 0 0 800 0 0 0 0 0 0 0\neth0: 100 0 0 0 0 0 0 0 200 0 0 0 0 0 0 0\nwlan0: 50 0 0 0 0 0 0 0 75 0 0 0 0 0 0 0\n",&rx,&tx));
    assert(rx==150 && tx==275);
    uint64_t gpu=0;
    assert(widget_parse_gpu("67\n",&gpu)&&gpu==67);
    assert(!widget_parse_gpu("101\n",&gpu));
    assert(!widget_parse_gpu("bad",&gpu));
    uint64_t data[WIDGET_RAW_COUNT]={0};
    assert(sangui_shm_widget_sample(0,1000,data,WIDGET_RAW_COUNT)==0);
    assert(sangui_shm_widget_sample(WIDGET_CPU|WIDGET_MEMORY,1000,data,WIDGET_RAW_COUNT)&WIDGET_CPU);
    assert(data[WIDGET_TOTAL]>0);
    uint64_t old=data[WIDGET_TOTAL];
    assert(sangui_shm_widget_sample(WIDGET_CPU|WIDGET_MEMORY,1001,data,WIDGET_RAW_COUNT)&WIDGET_CPU);
    assert(data[WIDGET_TOTAL]==old);
    puts("system widget parser and sampler tests passed");
}
