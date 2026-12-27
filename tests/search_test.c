#include "../native/search.h"
#include <assert.h>
#include <string.h>
int main(void){
 char*f=search_fold("ТЕЛЕГРАМ");assert(!strcmp(f,"телеграм"));g_free(f);
 f=search_fold("Ｔｅｌｅｇｒａｍ");assert(!strcmp(f,"telegram"));g_free(f);
 f=search_fold("\xff");assert(!*f);g_free(f);
 return 0;
}
