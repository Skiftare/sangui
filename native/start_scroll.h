#ifndef SANGUI_START_SCROLL_H
#define SANGUI_START_SCROLL_H
/* Integer logical-pixel geometry shared by renderer, pointer and tests. */
typedef struct {int width,height,top,viewport,cols,cell_w,cell_h,count,rows,content,max_scroll,gutter;} StartGrid;
typedef struct {int y,height;} StartThumb;
static inline int sg_min(int a,int b){return a<b?a:b;}
static inline int sg_max(int a,int b){return a>b?a:b;}
static inline int sg_clamp(int n,int lo,int hi){return sg_max(lo,sg_min(n,hi));}
static inline StartGrid start_grid_layout(int w,int h,int count,int query){
 StartGrid g={.width=w,.height=h,.top=62,.viewport=sg_max(1,h-72),.cols=query?1:sg_clamp((w-24)/90,1,5),.cell_h=query?48:76,.count=sg_max(0,count)};
 g.rows=(g.count+g.cols-1)/g.cols;g.content=g.rows*g.cell_h;g.max_scroll=sg_max(0,g.content-g.viewport);g.gutter=g.max_scroll?10:0;g.cell_w=sg_max(1,(w-24-g.gutter)/g.cols);return g;
}
static inline int start_grid_index(StartGrid g,int x,int y,int scroll){
 if(x<12||x>=12+g.cols*g.cell_w||y<g.top||y>=g.top+g.viewport)return -1;
 int xx=x-12,yy=y-g.top+sg_clamp(scroll,0,g.max_scroll);if(xx%g.cell_w>=g.cell_w-3||yy%g.cell_h>=g.cell_h-3)return -1;
 int i=(yy/g.cell_h)*g.cols+xx/g.cell_w;return i<g.count?i:-1;
}
static inline int start_grid_first(StartGrid g,int scroll){return sg_min(g.count,sg_clamp(scroll,0,g.max_scroll)/g.cell_h*g.cols);}
static inline int start_grid_last(StartGrid g,int scroll){return sg_min(g.count,((sg_clamp(scroll,0,g.max_scroll)+g.viewport+g.cell_h-1)/g.cell_h)*g.cols);}
static inline int start_grid_ensure(StartGrid g,int scroll,int i){
 if(i<0||i>=g.count)return sg_clamp(scroll,0,g.max_scroll);
 int top=(i/g.cols)*g.cell_h,bottom=top+g.cell_h;
 if(top<scroll)scroll=top;else if(bottom>scroll+g.viewport)scroll=bottom-g.viewport;
 return sg_clamp(scroll,0,g.max_scroll);
}
static inline StartThumb start_grid_thumb(StartGrid g,int scroll){
 if(!g.max_scroll)return (StartThumb){g.top,g.viewport};
 int ht=sg_clamp(g.viewport*g.viewport/sg_max(1,g.content),sg_min(18,g.viewport),g.viewport);
 int y=g.top+(g.viewport-ht)*sg_clamp(scroll,0,g.max_scroll)/g.max_scroll;return (StartThumb){y,ht};
}
static inline int start_grid_thumb_offset(StartGrid g,int pointer_y,int anchor){
 StartThumb t=start_grid_thumb(g,0);int range=g.viewport-t.height;if(range<=0)return 0;
 return sg_clamp((pointer_y-anchor-g.top)*g.max_scroll/range,0,g.max_scroll);
}
#endif
