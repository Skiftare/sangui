#ifndef SANGUI_VIDEO_PROCESS_H
#define SANGUI_VIDEO_PROCESS_H
#include <stdint.h>
/* Handles own exactly one non-daemonized child; no process-name signalling. */
int32_t sangui_shm_video_available(void);
uint64_t sangui_shm_video_start(const uint8_t*,uint64_t,const uint8_t*,uint64_t,const uint8_t*,uint64_t);
int32_t sangui_shm_video_status(uint64_t);
void sangui_shm_video_close(uint64_t);
#endif
