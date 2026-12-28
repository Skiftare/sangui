#ifndef SANGUI_SERVICE_POLICY_H
#define SANGUI_SERVICE_POLICY_H
#include <stdint.h>
int32_t sangui_shm_service_address_valid(const uint8_t*,uint64_t);
int32_t sangui_shm_service_address_equal(const uint8_t*,uint64_t,const uint8_t*,uint64_t);
int32_t sangui_shm_service_hypr_flags(const uint8_t*,uint64_t);
int32_t sangui_shm_service_layout_poll(uint64_t,uint64_t,int32_t);
int32_t sangui_shm_service_task_urgent(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_service_stable_order(const int32_t*,uint64_t,int32_t*,uint64_t);
int32_t sangui_shm_service_ws_visible(int32_t,int32_t);
int32_t sangui_shm_service_ws_active(int32_t,int32_t,int32_t,int64_t,int64_t);
int32_t sangui_shm_service_task_active(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_service_media_selected(const int32_t*,uint64_t,const uint8_t*,uint64_t,uint64_t);
int32_t sangui_shm_service_media_status(const uint8_t*,uint64_t);
int32_t sangui_shm_service_media_bits(int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_service_media_command(int32_t,int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_service_parse_cpu(const uint8_t*,uint64_t,uint64_t*,uint64_t);
int32_t sangui_shm_service_parse_memory(const uint8_t*,uint64_t,uint64_t*,uint64_t);
int32_t sangui_shm_service_parse_network(const uint8_t*,uint64_t,uint64_t*,uint64_t);
int32_t sangui_shm_service_parse_gpu(const uint8_t*,uint64_t);
int32_t sangui_shm_service_tray_score(int32_t,int32_t,uint64_t);
int32_t sangui_shm_service_tray_pixels(const uint8_t*,uint64_t,int32_t,int32_t,uint64_t,uint32_t*,uint64_t);
int32_t sangui_shm_service_tray_hidden(int32_t,int32_t,int32_t);
int32_t sangui_shm_service_tray_order(const int32_t*,uint64_t,const int32_t*,uint64_t,int32_t,int32_t*,uint64_t);
int32_t sangui_shm_service_tray_move(const int32_t*,uint64_t,const int32_t*,uint64_t,int32_t,int32_t,int32_t*,uint64_t);
int32_t sangui_shm_service_tray_generic(const uint8_t*,uint64_t);
int32_t sangui_shm_service_tray_registration(const uint8_t*,uint64_t,int32_t*,uint64_t);
int32_t sangui_shm_service_tray_retry(int32_t);
int32_t sangui_shm_service_tray_button(int32_t,int32_t);
int32_t sangui_shm_service_cc_command(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_service_notice_entry(const uint8_t*,uint64_t);
int32_t sangui_shm_service_notice_mutes(const uint8_t*,uint64_t);
int32_t sangui_shm_service_notice_privacy(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,int32_t);
#endif
