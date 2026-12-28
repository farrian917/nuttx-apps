#ifndef T2_GAME_RNG_H
#define T2_GAME_RNG_H
#include <stdint.h>

/* $1279A, RAM $FF0266..$FF026B. The word write to D1 preserves its
 * upper half. After ROR.L #1 only caller bit 16 reaches the result. */
struct game_rng { uint16_t a,b,c; };
static inline uint32_t game_random(struct game_rng *r,unsigned caller_bit16)
{
  uint16_t sum=(uint16_t)(r->b+0x5493u);
  uint32_t x=((uint32_t)sum<<16)|r->a;
  unsigned n=r->c&31u;
  x=(x<<n)|(x>>((32u-n)&31u));
  r->b^=sum;
  r->c=(uint16_t)((r->c^(uint16_t)x)-r->b);
  uint32_t mix=(r->c>>1)|(((x>>16)^caller_bit16)&1u)<<15;
  r->a=(uint16_t)((x>>16)^mix);
  return (x<<16)|r->a;
}

/* Level one $EFC4: update the draw stream for the two opening actors.
 * Their $3E categories are tracked independently from sprite rendering. */
static inline void game_surface(struct game_rng *r,uint8_t *tag,const uint8_t *rom,
                                unsigned player,unsigned x,unsigned y,unsigned vy,
                                unsigned handler,unsigned tile,unsigned layer,
                                unsigned player_pc,unsigned retired)
{
  unsigned kind;
  if((player_pc<0xaea5 || player_pc>=0xafd8) &&
     (player?(x<0x335 && ((!vy && y==239) || x<0x1e0)):x<0x200))kind=2;
  else {
    if(layer || (player && handler==2) || (!player && !retired && (tile==20 || tile==21)))return;
    kind=rom[0x47afc+(uint8_t)tile];
  }
  if(kind>2)return;
  unsigned base=128-32*kind;
  if(kind==0 && player && *tag>=180)*tag=140;
  else if(*tag<base || *tag>=(kind?base+32:180))
    *tag=(uint8_t)(base+(game_random(r,player || retired)&31));
  if(!player && !retired){if(kind==2)*tag=2;else if(y>=224)*tag=1;}
}
#endif
