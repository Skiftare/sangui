/* Only this test includes private transport internals, never a production bypass. */
#define SANGUI_BWRAP_PATH "/definitely-unavailable-sangui-test"
#include "../native/sandbox.c"
#include <assert.h>

int main(void) {
    uint8_t out[MAX_RESPONSE];
    const uint8_t request[]="{}\n";
    // A fake ELF cannot run when sandbox is absent.
    assert(sangui_plugin_run((const uint8_t *)"\177ELFfixture",11,request,sizeof request-1,out,sizeof out)<0);
    // Private fixture transport: only fixed synthetic tests, no plugin paths.
    char *const good[]={"/bin/sh","-c","printf ok",NULL};
    assert(bounded_exec(good,request,sizeof request-1,out,sizeof out,-1,-1)==2);
    assert(!memcmp(out,"ok",2));
    char *const over[]={"/bin/sh","-c","printf '%020000d' 0",NULL};
    assert(bounded_exec(over,request,sizeof request-1,out,sizeof out,-1,-1)<0);
    char *const timeout[]={"/bin/sh","-c","sleep 30",NULL};
    int64_t start=now_ms();
    assert(bounded_exec(timeout,request,sizeof request-1,out,sizeof out,-1,-1)<0);
    assert(now_ms()-start<2000);
    char path[]="/tmp/sangui-plugin-read-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);
    assert(write(fd,"abc",3)==3);close(fd);
    assert(sangui_plugin_read((uint8_t*)path,strlen(path),out,2)<0);
    assert(sangui_plugin_read((uint8_t*)path,strlen(path),out,3)==3);
    assert(!memcmp(out,"abc",3));
    assert(!unlink(path));assert(!symlink("/dev/null",path));
    assert(sangui_plugin_read((uint8_t*)path,strlen(path),out,3)<0);
    assert(!unlink(path));assert(!mkfifo(path,0600));
    assert(sangui_plugin_read((uint8_t*)path,strlen(path),out,3)<0);
    assert(!unlink(path));
    fd=filter_fd();assert(fd>=0);
    int flags=fcntl(fd,F_GET_SEALS);
    assert((flags&(F_SEAL_WRITE|F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL))==
                  (F_SEAL_WRITE|F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL));
    close(fd);
    puts("Native transport: missing sandbox, timeout, response cap, bounded file, sealed BPF passed");
    return 0;
}
