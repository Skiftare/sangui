#ifndef SANGUI_ICON_POLICY_H
#define SANGUI_ICON_POLICY_H
#include <stdint.h>
int32_t sangui_shm_icon_rle(const uint8_t*,uint64_t,int32_t,uint64_t,uint8_t*,uint64_t);
int32_t sangui_shm_icon_png(const uint8_t*,uint64_t);
int32_t sangui_shm_icon_mask_quality(const uint32_t*,uint64_t,int32_t,int32_t,uint64_t);
#endif
