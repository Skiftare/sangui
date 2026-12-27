#ifndef SANGUI_IPC_H
#define SANGUI_IPC_H
/* Single panel connection; compositor updates are processed on the UI thread. */
int ipc_open(void);
int ipc_events(void);
int ipc_fd(void);
void ipc_close(void);
int ipc_count(void);
int ipc_active(int i);
const char *ipc_label(int i);
const char *ipc_layout(void);
const char *ipc_title(void);
void ipc_preview(void);
int ipc_focus(int i);
#endif
