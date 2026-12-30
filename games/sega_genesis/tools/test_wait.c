#include <assert.h>
#include <stdio.h>
#include "genesis_wait.h"
int main(void)
{
  static unsigned char rom[0xb000];
  static const unsigned pc[]={0xa12e,0x6120,0xa0e4};
  const unsigned char code[][8]={{0xb2,0x79,0,255,3,176,103,248},
    {0xb0,0x79,0,255,3,176,103,248},{0x4a,0x79,0,255,2,34,102,248}};
  for(int i=0;i<3;i++){
    memcpy(rom+pc[i],code[i],8);
    assert(!t2_wait_valid(rom,pc[i]+7,i));
    assert(t2_wait_valid(rom,sizeof rom,i));
    for(int k=0;k<8;k++){
      rom[pc[i]+k]^=1;assert(!t2_wait_valid(rom,sizeof rom,i));rom[pc[i]+k]^=1;
    }
  }
  for(int n=-32;n<=512;n++)for(int first=4;first<=24;first+=2){
    int ref=n,left=n-t2_wait_cycles(n,first,10);
    while(ref>=first+10)ref-=first+10;
    assert(left==ref);
  }
  puts("PASS ROM guards and whole-pair cycle accounting");
}
