#include "../native/start_scroll.h"
#include <assert.h>
int main(void){
 StartGrid g=start_grid_layout(480,368,40,0);assert(g.cols==5&&g.viewport==296&&g.max_scroll>0);
 int s=19;assert(start_grid_index(g,16,62,s)==0);assert(start_grid_index(g,16,62+76-19,s)==5);
 assert(start_grid_index(g,16,61,s)==-1&&start_grid_index(g,16,358,s)==-1);
 assert(start_grid_index(g,479,90,s)==-1);
 assert(start_grid_first(g,s)==0&&start_grid_last(g,s)>15);
 int target=start_grid_ensure(g,0,39);assert(target==g.max_scroll&&start_grid_index(g,16,62,target)>0);
 StartThumb t=start_grid_thumb(g,target);assert(t.y+t.height==g.top+g.viewport);assert(start_grid_thumb_offset(g,t.y+t.height/2,t.height/2)==g.max_scroll);
 StartGrid narrow=start_grid_layout(280,300,30,0);assert(narrow.cols==2&&narrow.max_scroll>0);
 StartGrid search=start_grid_layout(480,160,1,1);assert(search.max_scroll==0&&start_grid_index(search,16,62,0)==0&&start_grid_index(search,16,110,0)==-1);
 return 0;
}
