#include "../native/history.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
int main(void) {
 struct clip_history h={0};
 const char *secret[]={"text/plain","application/x-kde-passwordManagerHint"};
 const char *private[]={"application/x-keepassxc","text/plain"};
 const char *regular[]={"text/plain","text/plain;charset=utf-8"};
 assert(!clip_mime(secret,2)); assert(!clip_mime(private,2));
 assert(!strcmp(clip_mime(regular,2),"text/plain;charset=utf-8"));
 assert(!clip_add(&h,CLIP_TEXT,"abc",3,1));
 clip_enable(&h,true);
 assert(clip_add(&h,CLIP_TEXT,"abc",3,1));
 assert(clip_add(&h,CLIP_TEXT,"abc",3,2)); assert(h.count==1 && h.items[0].stamp==2);
 assert(clip_pin(&h,h.items[0].id));
 assert(clip_add(&h,CLIP_TEXT,"def",3,3)); assert(h.count==2);
 assert(h.items[1].pinned);
 assert(!clip_add(&h,CLIP_TEXT,"x",CLIP_MAX_ITEM+1,3));
 assert(!clip_add(&h,CLIP_TEXT,"a\0b",3,3));
 uint64_t id=h.items[0].id; assert(clip_delete(&h,id)); assert(h.count==1);
 clip_expire(&h,CLIP_TTL+3); assert(h.count==0 && h.bytes==0);
 for(unsigned i=0;i<CLIP_MAX_ENTRIES+4;i++){char b[3]={(char)('A'+i/26),(char)('a'+i%26),0};assert(clip_add(&h,CLIP_TEXT,b,2,CLIP_TTL+4));}
 assert(h.count==CLIP_MAX_ENTRIES);
 clip_clear(&h);
 for(unsigned i=0;i<CLIP_MAX_ENTRIES;i++){char b=(char)('a'+i);assert(clip_add(&h,CLIP_TEXT,&b,1,1));assert(clip_pin(&h,h.items[0].id));}
 assert(!clip_add(&h,CLIP_TEXT,"overflow",8,1));assert(h.count==CLIP_MAX_ENTRIES);
 clip_expire(&h,CLIP_TTL+1);assert(!h.count&&!h.bytes);
 unsigned char *large=malloc(CLIP_MAX_ITEM);assert(large);
 for(unsigned i=0;i<5;i++){memset(large,'A'+i,CLIP_MAX_ITEM);assert(clip_add(&h,CLIP_TEXT,large,CLIP_MAX_ITEM,2));}
 assert(h.count==4&&h.bytes==CLIP_MAX_BYTES);free(large);
 assert(!clip_add(&h,CLIP_TEXT,"\xc0\xaf",2,3));
 assert(!clip_add(&h,CLIP_PNG,"not a png",9,3));
 clip_enable(&h,false); assert(!h.count && !h.bytes);
}
