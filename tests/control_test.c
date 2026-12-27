#include "../native/control.c"
#include <assert.h>
int main(void){
 assert(decode("toggle")==CTL_START);assert(decode("runner")==CTL_RUNNER);
 assert(decode("settings")==CTL_SETTINGS);assert(decode("stop")==CTL_STOP);
 assert(decode("reload")==CTL_RELOAD);assert(decode("tray")==CTL_TRAY);assert(decode("exec rm")==CTL_NONE);assert(decode("layout-refresh")==CTL_LAYOUT);
 puts("PASS: control protocol accepts only fixed commands");
}
