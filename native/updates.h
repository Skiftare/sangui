#ifndef SANGUI_UPDATES_H
#define SANGUI_UPDATES_H
#include <stdint.h>
enum { UPDATE_IDLE, UPDATE_CHECKING, UPDATE_READY, UPDATE_OFFLINE, UPDATE_ERROR, UPDATE_DOWNLOADING, UPDATE_STAGED, UPDATE_APPLYING, UPDATE_APPLIED, UPDATE_APPLY_FAILED };
int updates_kind(void);
int updates_status(void);
void updates_check(void);
int updates_stage(const char *tag);
int updates_busy(void);
uint64_t updates_revision(void);
int32_t sangui_shm_update_text(int32_t kind,int32_t index,uint8_t*out,uint64_t cap);
int32_t sangui_shm_update_status(void);
int32_t sangui_shm_update_kind(void);
int32_t sangui_shm_update_count(void);
int32_t sangui_shm_update_apply_ready(void);
void updates_fixture(int state);
#endif
