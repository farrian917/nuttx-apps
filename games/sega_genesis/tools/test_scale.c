#include <assert.h>
#include <stdio.h>
#include "t2gen_scale.h"
#ifdef CONFIG_GAMES_T2GEN_DISPLAY_800X480
# define WIDTH 800
# define HEIGHT 480
#else
# define WIDTH 1024
# define HEIGHT 600
#endif
static _Alignas(4) unsigned char src[224][320];
static uint32_t dst[HEIGHT*(WIDTH/4)+2];
int main(void){
  for(unsigned w=256;w<=320;w+=64){
    for(unsigned y=0;y<224;y++)for(unsigned x=0;x<320;x++)src[y][x]=(x*13+y*79)%251;
    dst[0]=dst[HEIGHT*(WIDTH/4)+1]=123;
    for(unsigned j=0;j<HEIGHT;j+=8) t2_band(dst+1+j*(WIDTH/4),src[0],w,j,8,WIDTH,HEIGHT);
    for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++)
      assert(((unsigned char *)(dst+1))[y*WIDTH+x]==src[y*224/HEIGHT][x*w/WIDTH]);
    assert(dst[0]==123 && dst[HEIGHT*(WIDTH/4)+1]==123);
  }
  puts("PASS full LCD H32/H40, all pixels and guards");
}
