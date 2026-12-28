#ifndef SANGUI_CONFIG_POLICY_ABI_H
#define SANGUI_CONFIG_POLICY_ABI_H
#include <stdint.h>
int32_t sangui_shm_cfg_name_allowed(const uint8_t*,uint64_t,int32_t);
uint32_t sangui_shm_cfg_hex_color(const uint8_t*,uint64_t,uint32_t);
uint32_t sangui_shm_cfg_mix_color(uint32_t,uint32_t,uint32_t);
uint32_t sangui_shm_cfg_on_accent(uint32_t);
uint32_t sangui_shm_cfg_builtin_color(int32_t,int32_t);
int32_t sangui_shm_cfg_motion_options(int32_t);
int32_t sangui_shm_cfg_motion_style(int32_t,int32_t);
int32_t sangui_shm_cfg_motion_default(int32_t);
int32_t sangui_shm_cfg_motion_duration(int32_t);
int32_t sangui_shm_cfg_motion_read_duration(int32_t,int32_t);
int32_t sangui_shm_cfg_image_allowed(const uint8_t*,uint64_t,int32_t);
int32_t sangui_shm_cfg_widget_decode(const uint8_t*,uint64_t,int32_t*,uint64_t,int32_t*,uint64_t,uint8_t*,uint64_t);
int32_t sangui_shm_cfg_widget_encode(const int32_t*,uint64_t,const int32_t*,uint64_t,const uint8_t*,uint64_t,uint8_t*,uint64_t);
int32_t sangui_shm_cfg_widget_valid(const int32_t*,uint64_t,const uint8_t*,uint64_t);
int32_t sangui_shm_cfg_widget_apply(int32_t,int32_t,int32_t,int32_t,const uint8_t*,uint64_t,int32_t,int32_t*,uint64_t,int32_t*,uint64_t,uint8_t*,uint64_t);
#endif
