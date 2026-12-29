#include <assert.h>
#include <stdio.h>
#include "t2gen_scale.h"
static _Alignas(4) unsigned char src[224][320];
static uint32_t dst[600*256+2];
int main(void){
  for(unsigned w=256;w<=320;w+=64){
    for(unsigned y=0;y<224;y++)for(unsigned x=0;x<320;x++)src[y][x]=(x*13+y*79)%251;
    dst[0]=dst[600*256+1]=123;
    for(unsigned j=0;j<600;j+=8) t2_band(dst+1+j*256,src[0],w,j,8);
    for(unsigned y=0;y<600;y++)for(unsigned x=0;x<1024;x++)
      assert(((unsigned char *)(dst+1))[y*1024+x]==src[y*224/600][x*w/1024]);
    assert(dst[0]==123 && dst[600*256+1]==123);
  }
  puts("PASS full LCD H32/H40, all pixels and guards");
}
