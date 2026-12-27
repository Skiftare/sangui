#ifndef SANGUI_START_PLACES_OPEN_H
#define SANGUI_START_PLACES_OPEN_H
#include <gio/gio.h>
enum { START_PLACE_INVALID=-1, START_PLACE_NO_HANDLER=-2, START_PLACE_LAUNCH_FAILED=-3 };
typedef int (*StartPlaceLaunch)(const char *uri,void *data);
int start_place_open_path(const char *path,StartPlaceLaunch launch,void *data);
GAppInfo *start_place_select_handler(void);
int start_place_launch_default(const char *uri,void *data);
#endif
