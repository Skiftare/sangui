#include "../native/window_preview.c"
#include <assert.h>
#include <stdio.h>
int main(void){
 uint64_t p;assert(address_parse("0x123456789abc",&p)&&p==0x123456789abcULL);
 assert(!address_parse("0x10000000000000000",&p)&&!address_parse("0x10;bad",&p)&&!address_parse("0x0",&p));
 assert(frame_valid(WL_SHM_FORMAT_XRGB8888,3840,2160,15360));
 assert(!frame_valid(WL_SHM_FORMAT_XRGB8888,8192,8192,32768));
 assert(!frame_valid(WL_SHM_FORMAT_XRGB8888,100,100,300)&&!frame_valid(0xffffffff,20,20,80));
 uint32_t pixels[]={0xff0000ff,0xff0000ff,0xffff0000,0xffff0000};
 Job j={.format=WL_SHM_FORMAT_XBGR8888,.w=2,.h=2,.stride=8,.pixels=pixels,.success=true,.inverted=true};
 cairo_surface_t*out=thumbnail(&j);assert(out);cairo_surface_flush(out);
 int stride=cairo_image_surface_get_stride(out);uint32_t*top=(uint32_t*)(cairo_image_surface_get_data(out)+stride*30);
 assert((top[50]&255)>128&&(top[50]&255)>(top[50]>>16&255));
 uint32_t*bottom=(uint32_t*)(cairo_image_surface_get_data(out)+stride*110);assert((bottom[50]>>16&255)>(bottom[50]&255));
 cairo_surface_destroy(out);
 j.cancelled=1;assert(!thumbnail(&j));
 puts("PASS: exact 64-bit preview identity, bounded buffer, color/orientation and cancellation");
}
