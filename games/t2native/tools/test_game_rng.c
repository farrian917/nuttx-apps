#include <assert.h>
#include <stdio.h>
#include "game_rng.h"
int main(void)
{
  struct game_rng r={0};
  uint32_t v=game_random(&r,1);
  assert(v==0x125 && r.a==0x125 && r.b==0x5493 && r.c==0xab6d);
  v=game_random(&r,0);
  assert(v==0xb524d06e && r.a==0xd06e && r.b==0xfdb5 && r.c==0x2094);
  v=game_random(&r,1);
  assert(v==0x248d2ceb && r.a==0x2ceb && r.b==0xaffd && r.c==0x541c);
  r=(struct game_rng){0x936c,0xab6d,0x9dd8};
  v=game_random(&r,1);
  assert(v==0x9394ef && r.a==0x94ef && r.b==0xab6d && r.c==0xf1de);
  puts("PASS $1279A: reset, terrain and approach vectors");
}
