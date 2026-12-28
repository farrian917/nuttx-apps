#ifndef T2_ROM_CHECK_H
#define T2_ROM_CHECK_H
#include "rom_logic.h"

static inline uint32_t t2_mix(uint32_t sig,uint32_t value)
{
  return (sig^value)*16777619u;
}

/* Same vector order as tools/test_rom.c. No ROM or emulator at runtime. */
static uint32_t t2_rom_check(void)
{
  uint32_t sig=2166136261u;
  for(unsigned p=0;p<256;p++)
    {
      uint16_t pad=t2_pad(p);
      sig=t2_mix(sig,pad);
      for(unsigned a=0;a<256;a++)for(unsigned k=0;k<4;k++)
        {
          uint8_t latch=(a^p)&1;
          uint16_t vx=0xfe42;
          uint8_t cmd=t2_action(pad,k,a,&latch,&vx);
          sig=t2_mix(sig,cmd);
          sig=t2_mix(sig,latch);
          sig=t2_mix(sig,vx);
        }
    }
  for(unsigned i=0;i<65536;i++)
    {
      uint16_t vx=i*173u,vy=i,x=i*331u,y=i*29u;
      t2_air((i>>6)&3,&vx,&vy);
      t2_integrate(&x,&y,vx,vy);
      sig=t2_mix(sig,vx);
      sig=t2_mix(sig,vy);
      sig=t2_mix(sig,x);
      sig=t2_mix(sig,y);
    }
  return sig;
}
#endif
