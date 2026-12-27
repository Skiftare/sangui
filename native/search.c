#include "search.h"
#include <string.h>

static char*fold(const char*s){
 if(!s||!g_utf8_validate(s,-1,NULL))return g_strdup("");
 char*n=g_utf8_normalize(s,-1,G_NORMALIZE_NFKC),*f=g_utf8_casefold(n,-1);g_free(n);return f;
}
static char*latinize(const char*s){
 static const char*letters[]={"a","b","v","g","d","e","zh","z","i","y","k","l","m","n","o","p","r","s","t","u","f","kh","ts","ch","sh","shch","","y","","e","yu","ya"};
 GString*out=g_string_new(NULL);
 for(const char*p=s;*p;p=g_utf8_next_char(p)){
   gunichar c=g_utf8_get_char(p);
   if(c>=0x430&&c<=0x44f)g_string_append(out,letters[c-0x430]);
   else if(c==0x451)g_string_append(out,"yo");else g_string_append_unichar(out,c);
 }
 GString*normalized=g_string_new(NULL);
 for(const char*p=out->str;*p;){
   if(g_str_has_prefix(p,"shch")){g_string_append(normalized,"sch");p+=4;}
   else if(g_str_has_prefix(p,"kh")){g_string_append_c(normalized,'h');p+=2;}
   else if(g_str_has_prefix(p,"yo")||g_str_has_prefix(p,"jo")){g_string_append_c(normalized,'e');p+=2;}
   else if(g_str_has_prefix(p,"iy")||g_str_has_prefix(p,"ij")){g_string_append_c(normalized,'i');p+=2;}
   else {g_string_append_c(normalized,*p);p++;}
 }
 g_string_free(out,TRUE);return g_string_free(normalized,FALSE);
}
SearchQuery search_query(const char*text){
 SearchQuery q={.folded=fold(text)};
 q.latin=latinize(q.folded);
 const char*ru="йцукенгшщзхъфывапролджэячсмитьбюё",*en="qwertyuiop[]asdfghjkl;'zxcvbnm,.`";
 GString*layout=g_string_new(NULL);
 for(const char*p=q.folded;*p;p=g_utf8_next_char(p)){
   gunichar c=g_utf8_get_char(p);const char*r=g_utf8_strchr(ru,-1,c);
   if(r)g_string_append_c(layout,en[g_utf8_pointer_to_offset(ru,r)]);
   else if(c<128&&strchr(en,(char)c))g_string_append_unichar(layout,g_utf8_get_char(g_utf8_offset_to_pointer(ru,strchr(en,(char)c)-en)));
   else g_string_append_unichar(layout,c);
 }
 q.layout=g_string_free(layout,FALSE);return q;
}
void search_query_clear(SearchQuery*q){g_free(q->folded);g_free(q->latin);g_free(q->layout);}
static int match(const char*q,const char*n,const char*i,int base){
 if(!*q)return 0;
 if(!strcmp(n,q)||!strcmp(i,q))return base;
 if(g_str_has_prefix(n,q)||g_str_has_prefix(i,q))return base+3;
 return strstr(n,q)||strstr(i,q)?base+6:100;
}
int search_rank(const SearchQuery*q,const char*name,const char*id){
 if(!*q->folded)return 0;
 char*n=fold(name),*i=fold(id);if(g_str_has_suffix(i,".desktop"))i[strlen(i)-8]=0;
 int rank=match(q->folded,n,i,0);
 if(rank>1&&*q->latin){char*ln=latinize(n),*li=latinize(i);int alt=match(q->latin,ln,li,1);if(alt<rank)rank=alt;g_free(ln);g_free(li);}
 if(rank>2&&strcmp(q->layout,q->folded)){int alt=match(q->layout,n,i,2);if(alt<rank)rank=alt;}
 g_free(n);g_free(i);return rank;
}
void search_backspace(char*text,gboolean word){
 char*end=text+strlen(text);if(end==text)return;
 char*p=g_utf8_find_prev_char(text,end);if(!p)return;
 if(word){
   while(p>text&&g_unichar_isspace(g_utf8_get_char(p)))p=g_utf8_find_prev_char(text,p);
   while(p>text){char*prev=g_utf8_find_prev_char(text,p);if(g_unichar_isspace(g_utf8_get_char(prev)))break;p=prev;}
 }else while(p>text&&g_unichar_combining_class(g_utf8_get_char(p)))p=g_utf8_find_prev_char(text,p);
 *p=0;
}
