#ifndef SANGUI_CONTROL_H
#define SANGUI_CONTROL_H
enum { CTL_NONE, CTL_START, CTL_RUNNER, CTL_SETTINGS, CTL_RELOAD, CTL_STOP, CTL_TRAY, CTL_LAYOUT, CTL_CAPTURE_REGION, CTL_CAPTURE_SCREEN };
int ctl_open(void);
int ctl_fd(void);
int ctl_next(void);
int ctl_send(const char *command);
void ctl_close(void);
#endif
