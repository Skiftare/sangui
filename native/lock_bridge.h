#ifndef SANGUI_LOCK_BRIDGE_H
#define SANGUI_LOCK_BRIDGE_H
#include <stdbool.h>
int sangui_lock_cli(bool check);
int sangui_lock_check(void);
int sangui_lock_launch(void);
#endif
