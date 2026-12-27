/* Run the genuine production transport against a compiled synthetic probe. */
#include "../native/sandbox.c"
#include <assert.h>

int main(int argc,char **argv) {
    if(argc!=2||argv[1][0]!='/')return 2;
    uint8_t *binary=malloc(MAX_ARTIFACT),out[MAX_RESPONSE];
    if(!binary)return 2;
    int n=sangui_plugin_read((uint8_t*)argv[1],strlen(argv[1]),binary,MAX_ARTIFACT);
    if(n<=0){free(binary);return 2;}
    char sentinel[]="/tmp/sangui-plugin-probe-XXXXXX";
    int fd=mkstemp(sentinel);
    if(fd<0){free(binary);return 2;}
    assert(write(fd,"fixture",7)==7);close(fd);
    const char *names[]={"HOME","DBUS_SESSION_BUS_ADDRESS","WAYLAND_DISPLAY","DISPLAY","SSH_AUTH_SOCK","SANGUI_FIXTURE_TOKEN"};
    for(size_t i=0;i<sizeof names/sizeof names[0];i++)assert(!setenv(names[i],"synthetic",1));
    char request[512];
    int req_len=snprintf(request,sizeof request,"%s\n",sentinel);
    int result=sangui_plugin_run(binary,(uint64_t)n,(uint8_t*)request,(uint64_t)req_len,out,sizeof out);
    unlink(sentinel);free(binary);
    if(result!=5||memcmp(out,"PASS\n",5)){
        fputs("Real sandbox isolation NOT verified (fail closed)\n",stderr);
        return 1;
    }
    puts("Real native sandbox isolation probe passed");
    return 0;
}
