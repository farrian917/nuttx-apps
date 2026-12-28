#ifndef T2_ROM_LOGIC_H
#define T2_ROM_LOGIC_H
#include <stdint.h>

/* Uploaded Genesis revision CRC32 2F75E896. Native block translations.
 * These are independent entry points, not a complete player tick. */

/* $616A..$61BE: UDLR ABC Start from $FF0006 -> $FF269A:B. */
static inline uint16_t t2_pad(uint8_t p)
{
  return (p&1)<<3 | (p&2)<<1 | (p&4)>>1 | (p&8)>>3 |
         (p&0x30)<<2 | (p&0x40)<<9 | (p&0x80)>>3;
}

/* $F532..$F604: default bindings from $EA10. Return $FF26A0,
 * before the later state overrides. Caller owns the $FF27AF latch. */
static inline uint8_t t2_action(uint16_t pad,uint8_t flags,uint8_t state,
                                uint8_t *latch,uint16_t *vx)
{
  uint8_t cmd=pad&15;
  if((flags&7)==2 && (state==5 || state==0x17 || state==2 || state==0x38))
    {
      cmd&=~2u;
      *vx=0;
    }
  if((flags&7)==3 && (state==6 || state==0x16 || state==0x39 || state==3))
    {
      cmd&=~1u;
      *vx=0;
    }
  if(pad&0x40)cmd|=0x80;
  else if(pad&0x80)cmd|=0x40;
  if(!(pad&0x8000))*latch=0;
  else if(!*latch)cmd|=0x20;
  return cmd;
}

/* $10962, object type 1 only. Low X fraction survives direction changes.
 * Stop before the branch-specific state dispatch at $109D8 / $FA4C. */
static inline void t2_air(uint8_t directions,uint16_t *vx,uint16_t *vy)
{
  unsigned hi=*vx>>8;
  if((directions&1) && (hi==0 || hi>=128))*vx=(*vx&255)|0x0200;
  else if((directions&2) && hi<128)*vx=(*vx&255)|0xfe00;
  if(*vy>=0x8000 || *vy<0x1000)*vy=(uint16_t)(*vy+0x8c);
}

/* $FC9E..$FCCA: add 8.8 velocity to the low position words.
 * Crossing a world page is handled later by the ROM, not here. */
static inline void t2_integrate(uint16_t *x,uint16_t *y,uint16_t vx,uint16_t vy)
{
  *x=(uint16_t)(*x+vx);
  *y=(uint16_t)(*y+vy);
}
#endif
