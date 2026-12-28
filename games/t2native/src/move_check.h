#ifndef T2_MOVE_CHECK_H
#define T2_MOVE_CHECK_H
#include "movement.h"
#include "rom_check.h"
#define MOVE_CASES 32768u
static struct move_context move_case(struct player *p,unsigned i)
{
  static const uint8_t terrain[]={1,2,3,5,6,7,8,9,10,0x16,0x17,0x1f,0x36,0x37,0x38,0x39,0x3d};
  static const uint16_t speed[]={0,0x200,0xfe00,0x180,0xff80,0x800,0xf800,0x40};
  *p=player_seed();
  uint8_t *o=p->obj;
  uint32_t v=i*2654435761u;
  p->terrain=terrain[i%sizeof terrain];
  o[3]=i%11;o[21]=(v>>18)%6;o[22]=(v>>13)&16;o[29]=(v>>26)&3;
  o[5]=v;o[6]=(v>>8)&255;o[8]=v>>16;o[9]=v>>24;
  if(i&1)o[6]=(uint8_t)((i>>1)%12-6);
  if(i&2)o[9]=(uint8_t)((i>>3)%12-6);
  behavior_velocity(o,speed[(v>>20)&7],i%3 ? speed[(v>>10)&7] : 0);
  return (struct move_context){i&255,(v>>7)&1,v>>20};
}
static inline uint32_t move_check(void)
{
  uint32_t sig=2166136261u;
  for(unsigned i=0;i<MOVE_CASES;i++)
    {
      struct player p;
      struct move_context c=move_case(&p,i);
      sig=t2_mix(sig,player_move(&p,&c));
      for(unsigned j=0;j<sizeof p.obj;j++)sig=t2_mix(sig,p.obj[j]);
    }
  return sig;
}
#endif
