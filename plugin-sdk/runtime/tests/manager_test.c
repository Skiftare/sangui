#define _GNU_SOURCE
#include "../native/manager_fs.c"
#include <assert.h>
/* This tests an unavailable sandbox and never executes input artifacts. */
int32_t sangui_plugin_run(const uint8_t*a,uint64_t l,const uint8_t*r,uint64_t n,uint8_t*out,uint64_t cap){
    (void)a;(void)l;(void)r;(void)n;(void)out;(void)cap;return -1;
}
#define B(x) (const uint8_t*)(x)
int main(void){
    char rootpath[]="/tmp/sangui-manager-test-XXXXXX";assert(mkdtemp(rootpath));uint64_t n=strlen(rootpath);
    const char *id="hello";char digest[65];memset(digest,'a',64);digest[64]=0;
    uint8_t out[16384];
    assert(!sangui_plugin_manager_probe());
    assert(sangui_plugin_manager_install(B(rootpath),n,B("../x"),4,B("{}"),2,B("artifact"),8,B(digest),64)<0);
    assert(!sangui_plugin_manager_install(B(rootpath),n,B(id),5,B("{}"),2,B("artifact"),8,B(digest),64));
    assert(sangui_plugin_manager_install(B(rootpath),n,B(id),5,B("{}"),2,B("artifact"),8,B(digest),64)<0);
    assert(sangui_plugin_manager_read(B(rootpath),n,B(id),5,3,out,sizeof out)<0); // default off
    assert(sangui_plugin_manager_list(B(rootpath),n,out,sizeof out)==6&&!memcmp(out,"hello\n",6));
    assert(sangui_plugin_manager_read(B(rootpath),n,B(id),5,1,out,2)<0);
    assert(!sangui_plugin_manager_approval(B(rootpath),n,B(id),5,B("{}"),2));
    assert(sangui_plugin_manager_read(B(rootpath),n,B(id),5,3,out,sizeof out)==2);
    assert(!sangui_plugin_manager_approval(B(rootpath),n,B(id),5,B(""),0));
    int r=open(rootpath,O_DIRECTORY|O_RDONLY);assert(r>=0);
    assert(!mkdirat(r,"original",0700));
    assert(sangui_plugin_manager_delete(B(rootpath),n,B("original"),8)<0);
    assert(!symlinkat("hello",r,"linked"));
    assert(sangui_plugin_manager_delete(B(rootpath),n,B("linked"),6)<0);
    int s=openat(r,"hello",O_DIRECTORY|O_RDONLY);assert(s>=0);
    assert(!write_file(s,"user-file",B("keep"),4));
    assert(sangui_plugin_manager_delete(B(rootpath),n,B(id),5)<0);
    assert(read_file(s,"user-file",out,sizeof out)==4);assert(!unlinkat(s,"user-file",0));close(s);
    assert(!sangui_plugin_manager_delete(B(rootpath),n,B(id),5));
    assert(!unlinkat(r,"linked",0));assert(!unlinkat(r,"original",AT_REMOVEDIR));close(r);assert(!rmdir(rootpath));
    puts("manager managed copy, default OFF, no symlinks, no arbitrary delete, missing sandbox passed");
}
