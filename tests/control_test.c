#include "../native/control.c"
#include <assert.h>
int main(void){
 assert(decode("toggle")==CTL_START);assert(decode("runner")==CTL_RUNNER);
 assert(decode("settings")==CTL_SETTINGS);assert(decode("stop")==CTL_STOP);
 assert(decode("reload")==CTL_RELOAD);assert(decode("tray")==CTL_TRAY);assert(decode("exec rm")==CTL_NONE);assert(decode("layout-refresh")==CTL_LAYOUT);assert(decode("capture-region")==CTL_CAPTURE_REGION&&decode("capture-screen")==CTL_CAPTURE_SCREEN);
 puts("PASS: control protocol accepts only fixed commands");
}
