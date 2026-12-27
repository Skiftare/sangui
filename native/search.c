#include "search.h"
#include <string.h>

char*search_fold(const char*s){
 if(!s||!g_utf8_validate(s,-1,NULL))return g_strdup("");
 char*n=g_utf8_normalize(s,-1,G_NORMALIZE_NFKC),*f=g_utf8_casefold(n,-1);g_free(n);return f;
}
