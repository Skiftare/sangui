#ifndef SANGUI_SYSTEM_WIDGETS_H
#define SANGUI_SYSTEM_WIDGETS_H
#include <stdbool.h>
#include <stdint.h>
enum { WIDGET_CPU=1, WIDGET_MEMORY=2, WIDGET_DISK=4, WIDGET_NETWORK=8, WIDGET_GPU=16 };
enum { WIDGET_TOTAL,WIDGET_IDLE,WIDGET_MEM_TOTAL,WIDGET_MEM_AVAILABLE,WIDGET_DISK_TOTAL,WIDGET_DISK_AVAILABLE,WIDGET_RX,WIDGET_TX,WIDGET_SAMPLE_MS,WIDGET_GPU_BUSY,WIDGET_RAW_COUNT };
bool widget_parse_gpu(const char *,uint64_t *);
bool widget_parse_cpu(const char *,uint64_t *,uint64_t *);
bool widget_parse_memory(const char *,uint64_t *,uint64_t *);
bool widget_parse_network(const char *,uint64_t *,uint64_t *);
int32_t sangui_shm_widget_sample(int32_t mask,uint64_t now,uint64_t *out,uint64_t len);
#endif
