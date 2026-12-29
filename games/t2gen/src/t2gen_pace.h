#ifndef T2GEN_PACE_H
#define T2GEN_PACE_H
#include <stdint.h>
struct t2_pace { uint64_t deadline; unsigned fraction; };
static inline void t2_advance(struct t2_pace *p)
{
  p->deadline+=33333;
  if(++p->fraction==3){p->fraction=0;p->deadline++;}
}
static inline int t2_draw(int play,uint32_t frame,unsigned divider)
{
  return play ? !(frame&1u) : frame%divider==0;
}
#endif
