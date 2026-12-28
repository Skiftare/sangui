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
int32_t sangui_clip_policy_row_at(int32_t,int32_t,int32_t,const int32_t*,uint64_t);
int32_t sangui_clip_policy_hit(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,const uint64_t*,uint64_t,const int32_t*,uint64_t,const int32_t*,uint64_t,uint64_t,uint64_t);
int32_t sangui_clip_policy_origins(const uint64_t*,uint64_t,const int32_t*,uint64_t,const uint64_t*,uint64_t,int32_t,int32_t*,uint64_t);
double sangui_clip_policy_ease(uint64_t,uint64_t,uint32_t);
int32_t sangui_clip_policy_motion_due(uint64_t,uint64_t,uint32_t);
int32_t sangui_clip_policy_action(int32_t,int32_t,int32_t,int32_t,int32_t);
#endif
