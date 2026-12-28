#ifndef T2_WORLD_HIT_H
#define T2_WORLD_HIT_H
#include "player_script.h"

/* $3EEC6: $8A sets a bit; $0A adds $FE to $FF2BD6 (player +27).
 * $19 compares the wrapped byte to $C8, not the original health. */
static inline void world_hit(struct player *p,struct player_script *s)
{
  script_signal71(s);
  uint8_t hp=(uint8_t)(p->obj[27]-2);
  p->obj[27]=hp<200?hp:0;
}

/* Entry points $3EEB1 and $3EF0C. The object scheduler supplies the
 * cached distance at object +31, not a fresh delta after player motion.
 * Return true only if the caller must execute $3EEC6. */
static inline int world_attack(unsigned type,unsigned distance,unsigned flags,
                               const struct player *p,uint16_t pad)
{
  if(type==0x20)return distance<=25 && !(flags&8);
  if(type!=0x25 || distance>5)return 0;
  const uint8_t *o=p->obj;
  if(o[9]<=0xdf)
    {
      if(o[3]==3 && o[6]<=0x1f)return 0;
      if(o[3]==2 && (o[6]>=0xe7 || (o[6]>=0x0c && o[6]<=0x3d)))return 0;
    }
  return o[9]<0xe0 || (!(o[35]&4) && (uint8_t)pad!=4);
}

/* Only objects that reached their attack opcode this tick are eligible.
 * These are not persistent hitboxes. Consume them after player dispatch. */
struct attack_batch
{
  struct { uint16_t distance; uint8_t type,flags; } entry[16];
  unsigned count;
};
static inline int world_queue_attack(struct attack_batch *b,uint8_t type,
                                     uint16_t distance,uint8_t flags)
{
  if((type!=0x20 && type!=0x25) || b->count>=sizeof b->entry/sizeof b->entry[0])return 0;
  b->entry[b->count].type=type;
  b->entry[b->count].flags=flags;
  b->entry[b->count++].distance=distance;
  return 1;
}
static inline void world_attacks(struct attack_batch *b,struct player *p,
                                 struct player_script *s,uint16_t pad)
{
  for(unsigned i=0;i<b->count;i++)
    if(world_attack(b->entry[i].type,b->entry[i].distance,b->entry[i].flags,p,pad))
      world_hit(p,s);
  b->count=0;
}
#endif
