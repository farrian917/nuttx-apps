#ifndef T2_ACTOR_ANIMATION_H
#define T2_ACTOR_ANIMATION_H
#include "player.h"
#include "sprites.h"

/* ROM 2F75E896, $76D0 and $7978. Each packet expands to four
 * column-major 8x8 patterns. The high address bytes live separately. */
static int actor_pattern(const uint8_t *rom,size_t size,unsigned id,uint8_t *out)
{
  if(id>=4096 || size<0xfa0f4)return 0;
  unsigned at=0xb6832+((unsigned)rom[0xf70f4+id]<<16)+map_be(rom+0xf80f4+2*id);
  unsigned used=0;
  while(at<0xf70f4)
    {
      unsigned op=rom[at++];
      if(op==255)return used==128;
      unsigned n=op<128?128-op:1+(op-128)/2;
      if(n>128-used)return 0;
      if(op<128)
        {
          if(at+n>0xf70f4)return 0;
          memcpy(out+used,rom+at,n);at+=n;
        }
      else
        {
          if((op&1) && at>=0xf70f4)return 0;
          memset(out+used,(op&1)?rom[at++]:0,n);
        }
      used+=n;
    }
  return 0;
}

/* First-level setup, CRAM lines zero and one ($FA0F6). Call after tile_palette. */
static inline void actor_palette(struct tile_bank *t,const uint8_t *src)
{
  for(unsigned j=0;j<32;j++,src+=2)
    {
      unsigned c=map_be(src);
      t->red[j]=((c>>1)&7)*255/7;
      t->green[j]=((c>>5)&7)*255/7;
      t->blue[j]=((c>>9)&7)*255/7;
    }
}

/* Zero-initialize once per ROM. Native pattern indices replace VDP slots.
 * Callers retain the same cache through successive player_tick calls. */
struct actor_cache
{
  uint8_t pixels[64*128];
  uint16_t tag[64]; /* id+1; zero is empty */
  struct native_sprite parts[80];
  unsigned next,loads;
};

/* $7378 / $74A0: the state machine owns animation timing and writes
 * obj[1:2]. Return the number of visible pieces, or -1 on invalid data. */
static int actor_append(struct actor_cache *c,const uint8_t *rom,size_t size,
                       const uint8_t *o,unsigned area,unsigned cx,unsigned cy,
                       unsigned first)
{
  if(first>80)return -1;
  unsigned frame=pl_le(o+1);
  if(!o[0] || !frame || o[4]!=area || (o[30]&64))return first;
  if(size<0xfa0f4 || cx>65535 || cy>65535)return -1;
  int x=(int)pl_le(o+6)-(int)cx,y=(int)pl_le(o+9)-(int)cy;
  if(x < -64 || x>320 || y < -64 || y>288)return first;
  const uint8_t *rec=rom+0x20000+frame;
  unsigned count=map_be(rec),visible=first;
  if(count>53 || frame+2+4*count>65536)return -1;
  uint64_t pinned=0;
  for(unsigned i=0;i<first;i++)pinned|=UINT64_C(1)<<((c->parts[i].attr>>2)&63);
  for(unsigned i=0;i<count;i++)
    {
      const uint8_t *part=rec+2+4*i;
      int sx=x+(int8_t)part[2],sy=y+1+(int8_t)part[3];
      if(sx<=-16 || sx>=256 || sy<=-16 || sy>=448)continue;
      unsigned attr=map_be(part),key=(attr&4095)+1,slot=0;
      while(slot<64 && c->tag[slot]!=key)slot++;
      if(slot==64)
        {
          /* Never evict a pattern referenced earlier in this frame. */
          if(pinned==UINT64_MAX)return -1;
          slot=c->next;
          while(pinned&(UINT64_C(1)<<slot))slot=(slot+1)&63;
          c->tag[slot]=0;
          if(!actor_pattern(rom,size,key-1,c->pixels+128*slot))return -1;
          c->tag[slot]=key;c->next=(slot+1)&63;c->loads++;
        }
      pinned|=UINT64_C(1)<<slot;
      unsigned flags=((attr&0xf000)>>1)|((o[22]&16)?0x8000:0);
      if(visible>=80)return -1;
      c->parts[visible++]=(struct native_sprite){sx,sy,2,2,flags|4*slot};
    }
  return (int)visible;
}
static inline int actor_frame(struct actor_cache *c,const uint8_t *rom,size_t size,
                              const struct player *p,unsigned area,unsigned cx,unsigned cy)
{
  return actor_append(c,rom,size,p->obj,area,cx,cy,0);
}
#endif
