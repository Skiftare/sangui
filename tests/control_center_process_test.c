#include "../native/control_center.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    int p[CC_FIELDS];
    sangui_shm_cc_enable(CC_AUDIO_MASK);
    sangui_shm_cc_snapshot(p,CC_FIELDS);
    assert(p[CC_AUDIO]==58&&p[CC_MUTE]==0);
    assert(sangui_shm_cc_action(CC_AUDIO,-1)==-1);
    assert(sangui_shm_cc_action(CC_AUDIO,101)==-1);
    assert(sangui_shm_cc_action(CC_AUDIO,37)==0);
    sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_AUDIO]==37);
    assert(sangui_shm_cc_action(CC_MUTE,1)==0);
    sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_MUTE]==1);
    assert(sangui_shm_cc_action(CC_AUDIO,42)==-1);
    sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_AUDIO]==37);
    sangui_shm_cc_enable(0);
    sangui_shm_cc_snapshot(p,CC_FIELDS);assert(p[CC_AUDIO]==-1&&p[CC_MUTE]==-1);
    puts("Mock wpctl: bounded input, observed state, failure leaves actual state intact");
}
