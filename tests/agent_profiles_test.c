#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../native/agent_hub.h"
int32_t sangui_shm_acp_profile_save(int32_t,const uint8_t*,uint64_t,const uint8_t*,uint64_t);
int32_t sangui_shm_acp_profile_load(int32_t,int32_t,uint8_t*,uint64_t);
int32_t sangui_shm_acp_profile_choose(int32_t);
int32_t sangui_shm_acp_profile_selected(void);
int32_t sangui_shm_acp_profile_side(int32_t);
int32_t sangui_shm_acp_cwd(const uint8_t*,uint64_t,uint8_t*,uint64_t);
static int save(int i,const char*c,const char*a){return sangui_shm_acp_profile_save(i,(const uint8_t*)c,strlen(c),(const uint8_t*)a,strlen(a));}
static void eq(int i,int field,const char*s){uint8_t b[256]={0};int n=sangui_shm_acp_profile_load(i,field,b,sizeof b);assert(n==(int)strlen(s)&&!memcmp(b,s,n));}
int main(void){
 char tmp[]="/tmp/sangui-profile-XXXXXX";assert(mkdtemp(tmp));assert(setenv("XDG_CONFIG_HOME",tmp,1)==0);
 const char*a="[\"/opt/agent with spaces/bin\",\"acp\"]";
 assert(save(0,"/home/test/project with spaces",a)==0);assert(save(7,"/home/test/second","[\"custom\",\"--acp\"]")==0);
 eq(0,0,"/home/test/project with spaces");eq(0,1,a);eq(7,0,"/home/test/second");assert(sangui_shm_acp_profile_selected()==7);assert(sangui_shm_acp_profile_choose(0)==0&&sangui_shm_acp_profile_selected()==0);
 assert(sangui_shm_acp_profile_side(1)==0&&sangui_shm_acp_profile_side(-1)==1);
 assert(save(3,"/tmp","[\"test\",\"--api-key\",\"fixture-secret\"]")<0);assert(save(3,"/tmp","[\"test\",\"TOKEN=x\"]")<0);assert(save(3,"relative","[\"test\"]")<0);
 char f[512];snprintf(f,sizeof f,"%s/sangui/agent-hub.ini",tmp);struct stat st;assert(!stat(f,&st)&&!(st.st_mode&0077));
 FILE*out=fopen(f,"w");assert(out);fputs("[invalid",out);fclose(out);uint8_t b[256];assert(sangui_shm_acp_profile_load(0,0,b,sizeof b)<0);assert(sangui_shm_acp_profile_selected()==0);
 assert(save(2,"/tmp","[\"new\"]")==0);eq(2,1,"[\"new\"]");unlink(f);snprintf(f,sizeof f,"%s/sangui/agent-hub.lock",tmp);unlink(f);snprintf(f,sizeof f,"%s/sangui",tmp);rmdir(f);rmdir(tmp);puts("Agent profiles: independent persistence, path spaces, corrupt config and credential rejection passed");
}
