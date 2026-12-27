#ifndef SANGUI_CLIP_POLICY_H
#define SANGUI_CLIP_POLICY_H
#include <stdint.h>
/* Metadata-only Blood ABI: never pass payload pointers or strings. */
int32_t sangui_clip_policy_expired(int32_t,uint64_t,uint64_t);
int32_t sangui_clip_policy_admit(int32_t,uint64_t);
int32_t sangui_clip_policy_partition(int32_t,uint32_t);
int32_t sangui_clip_policy_destination(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_clip_policy_capacity(int32_t,int32_t,uint64_t,uint64_t);
int32_t sangui_clip_policy_evict(int32_t,uint32_t,uint64_t,uint64_t);
int32_t sangui_clip_policy_selected(int32_t,int32_t,int32_t);
int32_t sangui_clip_policy_offset(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_clip_policy_demand(int32_t,int32_t,int32_t,int32_t);
#endif
