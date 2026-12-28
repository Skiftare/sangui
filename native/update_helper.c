#define _GNU_SOURCE
#include "update_helper.h"
#include <glib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

int update_helper_fd(const char *path,const char *expected){
 if(!path||!expected||strlen(expected)!=64)return -1;
 for(int i=0;i<64;i++)if(!(expected[i]>='0'&&expected[i]<='9')&&!(expected[i]>='a'&&expected[i]<='f'))return -1;
 char *canonical=realpath(path,NULL);int exact=canonical&&!strcmp(canonical,path);free(canonical);if(!exact)return -1;
 int in=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(in<0)return -1;
 struct stat st;int fd=-1;
 if(fstat(in,&st)||!S_ISREG(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&0022)||st.st_size<=0||st.st_size>256*1024)goto done;
 GByteArray*b=g_byte_array_sized_new((guint)st.st_size);unsigned char chunk[8192];ssize_t n;
 while((n=read(in,chunk,sizeof chunk))>0){if((size_t)n>256*1024-b->len){n=-1;break;}g_byte_array_append(b,chunk,(guint)n);}
 char*hash=n==0?g_compute_checksum_for_data(G_CHECKSUM_SHA256,b->data,b->len):NULL;
 if(hash&&!strcmp(expected,hash)&&b->len){
  fd=memfd_create("sangui-update-helper",MFD_CLOEXEC|MFD_ALLOW_SEALING);
  if(fd>=0){size_t off=0;while(off<b->len){ssize_t m=write(fd,b->data+off,b->len-off);if(m<=0)break;off+=(size_t)m;}
   if(off!=b->len||lseek(fd,0,SEEK_SET)<0||fcntl(fd,F_ADD_SEALS,F_SEAL_SEAL|F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_WRITE)<0){close(fd);fd=-1;}
  }
 }
 g_free(hash);g_byte_array_unref(b);
 done:close(in);return fd;
}
