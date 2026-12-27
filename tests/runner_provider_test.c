#include "../native/runner_provider.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 const char google[]="xdg-open\0https://www.google.com/search?q=a%20b%26x\0";
 const char invalid[]="xdg-open\0http://example.org/\0", shell[]="/bin/sh\0-c\0true\0";
 assert(runner_provider_spawn((const uint8_t*)invalid,sizeof invalid-1)==-1);
 assert(runner_provider_spawn((const uint8_t*)shell,sizeof shell-1)==-1);
 assert(runner_provider_spawn((const uint8_t*)google,sizeof google-1)==0);
 puts("PASS: validated explicit argv dispatch");return 0;
}
