#include "../native/search.h"
#include <assert.h>
#include <string.h>
int main(void){
 SearchQuery q=search_query("телеграм");
 assert(search_rank(&q,"Telegram","org.telegram.desktop")==1);
 assert(search_rank(&q,"Телеграм","telegram-other.desktop")==0);
 assert(search_rank(&q,"Telegram X","telegram-x.desktop")>1);assert(search_rank(&q,"Телеграм Бот","telegram-bot.desktop")>1);
 search_query_clear(&q);
 q=search_query("еуд");assert(search_rank(&q,"Telegram","telegram.desktop")==5);search_query_clear(&q);
 q=search_query("BRAUZER");assert(search_rank(&q,"Браузер","browser.desktop")==1);search_query_clear(&q);
 q=search_query("SKHEMA");assert(search_rank(&q,"СХЕМА","schemes.desktop")<100);search_query_clear(&q);
 char text[64]="hello мир  ";search_backspace(text,1);assert(!strcmp(text,"hello "));
 search_backspace(text,1);assert(!*text);search_backspace(text,1);assert(!*text);
 strcpy(text,"Привет  ");search_backspace(text,0);assert(!strcmp(text,"Привет "));
 search_backspace(text,1);assert(!*text);
 strcpy(text,"слово");search_backspace(text,0);assert(!strcmp(text,"слов"));
 return 0;
}
