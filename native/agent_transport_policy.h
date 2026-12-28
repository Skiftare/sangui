#ifndef SANGUI_AGENT_TRANSPORT_POLICY_H
#define SANGUI_AGENT_TRANSPORT_POLICY_H
#include <stdint.h>
int32_t sangui_shm_agent_ascii(const uint8_t*,uint64_t,uint8_t*,uint64_t);
int32_t sangui_shm_agent_envelope(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t);
int32_t sangui_shm_agent_profile_arg(const uint8_t*,uint64_t,int32_t);
int32_t sangui_shm_agent_profile_path(const uint8_t*,uint64_t);
#endif
