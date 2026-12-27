#ifndef SANGUI_SEARCH_H
#define SANGUI_SEARCH_H
#include <glib.h>
typedef struct { char *folded,*latin,*layout; } SearchQuery;
SearchQuery search_query(const char *text);
void search_query_clear(SearchQuery *q);
int search_rank(const SearchQuery *q,const char *name,const char *id);
void search_backspace(char *text,gboolean word);
#endif
