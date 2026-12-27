#include "../native/control_center.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    int p[CC_FIELDS];
    sangui_shm_cc_snapshot(p,CC_FIELDS);
    for(int i=0;i<CC_FIELDS;i++) assert(p[i]==-1);
    assert(sangui_shm_cc_action(CC_AUDIO,-1)==-1);
    assert(sangui_shm_cc_action(CC_BRIGHTNESS,101)==-1);
    assert(sangui_shm_cc_action(CC_WIFI,2)==-1);
    assert(sangui_shm_cc_action(CC_PRIVACY,1)==-1);
    sangui_shm_cc_enable(0);
    puts("Control Center inactive/invalid actions verified");
}
