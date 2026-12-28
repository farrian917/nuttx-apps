#ifndef T2_BEHAVIOR_CHECK_INCLUDED
#define T2_BEHAVIOR_CHECK_INCLUDED
#include "behavior.h"
#include "rom_check.h"

/* Deterministic fixtures shared between host oracle and MCU. */
static void behavior_vector(struct player *p,struct behavior_env *e,unsigned h,unsigned n)
{
  *p=player_seed();
  uint8_t *o=p->obj;
  o[21]=h;o[27]=n&1;o[30]=(n>>1)&9;o[4]=n&7;
  o[6]=n*73;o[9]=n;o[10]=n^0xaa;o[20]=n>>3;
  behavior_velocity(o,n*319u,n%4==0 ? 0 : n*997u);
  p->terrain=(uint8_t[]){1,0x1c,0x1d,0x3f,0x3f,2,0,2}[n&7];
  *e=(struct behavior_env){0x1234,n&3,n%3==0 ? 6 : n%3==1 ? 9 : 0,0x80,1,2};
}
static inline uint32_t behavior_check(void)
{
  uint32_t sig=2166136261u;
  for(unsigned h=0;h<=72;h++)for(unsigned n=0;n<256;n++)
    {
      struct player p;
      struct behavior_env e;
      behavior_vector(&p,&e,h,n);
      sig=t2_mix(sig,behavior_target(h));
      sig=t2_mix(sig,player_dispatch(&p,&e));
      for(unsigned j=0;j<sizeof p.obj;j++)sig=t2_mix(sig,p.obj[j]);
      sig=t2_mix(sig,p.latch);sig=t2_mix(sig,e.jump_y);
      sig=t2_mix(sig,e.request);sig=t2_mix(sig,e.ba);sig=t2_mix(sig,e.bb);
    }
  return sig;
}
#endif
