#ifndef SANGUI_CHOOSER_POLICY_ABI_H
#define SANGUI_CHOOSER_POLICY_ABI_H
#include <stdint.h>
int32_t sangui_shm_chooser_kind(int32_t);
int32_t sangui_shm_chooser_extension(int32_t,int32_t,uint8_t*,uint64_t);
int32_t sangui_shm_chooser_extension_match(int32_t,const uint8_t*,uint64_t);
int32_t sangui_shm_chooser_token(const uint8_t*,uint64_t);
int32_t sangui_shm_chooser_uri(const uint8_t*,uint64_t);
int32_t sangui_shm_chooser_parent(const uint8_t*,uint64_t);
int32_t sangui_shm_picker_layout(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,int32_t*,uint64_t);
int32_t sangui_shm_picker_reveal(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_picker_scroll(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_picker_tab(int32_t,int32_t);
int32_t sangui_shm_picker_move(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_picker_target(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,const int32_t*,uint64_t,int32_t,int32_t);
int32_t sangui_shm_picker_key(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_picker_edit_plan(const uint8_t*,uint64_t,int32_t,int32_t,int32_t,int32_t,int32_t,int32_t*,uint64_t);
void sangui_shm_picker_paint(uint64_t,uint64_t,int32_t,int32_t,int32_t,int32_t,int32_t,const int32_t*,uint64_t,const int32_t*,uint64_t,const uint32_t*,uint64_t);
#endif
