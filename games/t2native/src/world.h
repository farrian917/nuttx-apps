#ifndef T2_WORLD_H
#define T2_WORLD_H
#include <string.h>
#include "movement.h"

/* Level 1 only. All offsets below require the CRC-checked ROM window. */
#define WORLD_BASE 0x14688u
#define WORLD_BYTES (0x17926u-WORLD_BASE)
struct world
{
  uint8_t flags[10],saved[6],camera,count;
  uint8_t anim[10][13]; /* $FF3AD7, little-endian sprite and script */
};

/* $EA64 / $105E4. The next directory offset terminates each list. */
static int world_lookup(const uint8_t *map,unsigned page,unsigned slot,
                        const uint8_t **entry)
{
  const uint8_t *dir=map+(0x17879-WORLD_BASE);
  if(dir[0]!=11 || page>=dir[0])return -1;
  unsigned start=pl_be(dir+1+2*page)+8;
  unsigned end=pl_be(dir+3+2*page);
  unsigned base=25+8*(page+1);
  if(start<base || end>WORLD_BYTES-(0x17879-WORLD_BASE) || start>end ||
     (start-base)%6 || (end-start)%6 || slot>=(end-start)/6)return -1;
  unsigned index=(start-base)/6+slot;
  if(index>=10)return -1;
  *entry=dir+start+6*slot;
  return index;
}

/* Bank-relative ROM words must fit the entire descriptor or frame. */
static int world_span(unsigned address,unsigned size)
{
  return address>=0x4688u && address-0x4688u<=WORLD_BYTES-size;
}

static int world_valid_anim(const uint8_t *map,const uint8_t *e)
{
  if(!e[4])return 1;
  unsigned addr=pl_be(map+4u*(e[4]-1));
  if(!world_span(addr,10))return 0;
  return world_span(pl_be(map+(addr-0x4688u)+8),6);
}

/* $12CDA / $130DC */
static void world_spawn(struct world *w,const uint8_t *map,const uint8_t *e,
                        unsigned src,unsigned dst)
{
  if(!e[4]){w->flags[src]|=2;return;}
  const uint8_t *desc=map+4*(e[4]-1);
  const uint8_t *s=map+(pl_be(desc)-0x4688);
  uint8_t *a=w->anim[w->count++];
  a[0]=s[1];a[1]=s[0];a[2]=e[0];a[3]=s[3];
  a[4]=desc[3]&30;a[5]=0;a[6]=desc[3]&192;a[7]=desc[2]&3;
  a[8]=s[9];a[9]=s[8];a[10]=0;a[11]=dst;a[12]=src;
}

/* $13354, then $13400: update both endpoints, retire paired entries. */
static void world_tick(struct world *w,const uint8_t *map)
{
  for(unsigned i=0;i<w->count;i++)
    {
      uint8_t *a=w->anim[i];
      if(!world_span(pl_le(a+8),6))
        {a[0]=a[1]=0;a[3]|=2;continue;}
      const uint8_t *s=map+(pl_le(a+8)-0x4688);
      a[10]++;
      if(a[3]&2)
        for(unsigned j=11;j<=12;j++)
          {
            uint8_t *f=w->flags+a[j];
            *f=(*f&~2u)|((s[4]&64)>>5);
          }
      if(!(s[4]&128) && ((s[5]-a[10])&128))
        {
          if(!world_span(pl_be(s+2),6))
            {a[0]=a[1]=0;a[3]|=2;continue;}
          a[9]=s[2];a[8]=s[3];a[10]=0;
          s=map+(pl_le(a+8)-0x4688);
          a[0]=s[1];a[1]=s[0];
        }
    }
  for(unsigned i=0;i<w->count;)
    {
      uint8_t *a=w->anim[i];
      if(a[0] || a[1]){i++;continue;}
      if(a[3]&2)
        {
          for(unsigned j=0;j<w->count;j++)
            {
              uint8_t *b=w->anim[j];
              if(a[11]==b[12] && a[12]==b[11])b[0]=b[1]=0;
            }
          w->flags[a[11]]&=~3u;w->flags[a[12]]&=~3u;
        }
      w->count--;
      if(i!=w->count)memcpy(a,w->anim[w->count],13);
      i=0;
    }
}

/* $F3D6 forces entry without the normal timer or script re-entry. */
static int world_event(struct player *p,const uint8_t *bank,unsigned event)
{
  uint8_t *o=p->obj;
  unsigned t=pl_transition(p,bank,event,1);
  if(t==0xffff)t=pl_transition(p,bank,2,1);
  if(t==0xffff)return 0;
  unsigned base=pl_le(o+15);
  unsigned dest=pl_be(bank+base+((bank[base]+2*(t>>8)-2)&255));
  const uint8_t *row=bank+((dest+bank[dest+1]+8*(t&255))&65535);
  o[2]=row[0];o[1]=row[1];o[16]=dest>>8;o[15]=(uint8_t)dest;
  o[35]=row[7];o[20]=(uint8_t)t;o[18]=0;
  if(!(o[29]&128))o[21]=(row[3]&63)+1;
  return 1;
}

/* $10776 player route. Return -1 invalid, 0 waiting, 1 transferred. */
static int world_enter(struct world *w,struct player *p,const uint8_t *map,
                       const uint8_t *bank,unsigned page,unsigned token)
{
  const uint8_t *e,*other;
  uint8_t *o=p->obj;
  int src=world_lookup(map,page,token&15,&e);
  if(src<0 || o[0]!=1 || o[17]!=3)return -1;
  int dst=world_lookup(map,e[0],e[5]&15,&other);
  unsigned offset=(0x176f1-WORLD_BASE)+3*(e[1]==255?0:e[1]);
  if(dst<0 || offset>WORLD_BYTES-3)return -1;
  /* $1067E: the reverse endpoint may reference a different return slot. */
  if(!(w->flags[src]&1))
    {
      if(w->count+!!e[4]+!!other[4]>10 || !world_valid_anim(map,e) ||
         !world_valid_anim(map,other))return -1;
      w->flags[src]|=1;w->flags[dst]|=1;
      world_spawn(w,map,e,src,dst);
      world_spawn(w,map,other,dst,src);
    }
  if(!(w->flags[src]&2))return 0;
  memcpy(w->saved,o+6,2);memcpy(w->saved+2,o+9,2);memcpy(w->saved+4,o+3,2);
  w->camera=2;
  o[3]=e[0];o[30]|=128;
  const uint8_t *spawn=map+offset;
  o[6]=spawn[0];o[9]=spawn[1];
  for(unsigned i=0;i<3;i++)if(!world_event(p,bank,spawn[2]))return -1;
  const uint8_t *dir=map+(0x17879-WORLD_BASE);
  const uint8_t *dest=dir+pl_be(dir+1+2*o[3]);
  o[7]=dest[3]&15;o[10]=dest[3]>>4;o[4]=dest[2];
  return 1;
}
static const uint8_t world_pages[]={2,2,6,6,6,8,9,10,10,10};
static const uint8_t world_tokens[]={128,129,128,129,130,128,128,128,129,130};
#endif
