#ifndef SANGUI_RUNNER_PROVIDER_H
#define SANGUI_RUNNER_PROVIDER_H
#include <stdint.h>
int runner_provider_spawn(const uint8_t *argv,uint64_t size,const uint8_t *clipboard,uint64_t clipboard_size);
#endif
