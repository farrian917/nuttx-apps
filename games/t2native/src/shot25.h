#ifndef T2_SHOT25_H
#define T2_SHOT25_H
#include "world_hit.h"

/* First-area type $25. pc==0 is free. Coordinates are world pixels. */
struct shot25
{
  uint16_t pc,x,distance;
  uint8_t y,attr,terrain;
  int8_t dx;
};

static inline unsigned shot25_spawn(struct shot25 *s,const uint8_t *o)
{
  if(o[30]&8)return 0x388e5;
  if(s->pc || o[4] || o[3]>5 || o[7]!=o[3] || o[9]<28)return 0x3ee59;
  int right=(o[28]&32)!=0;
  int x=(int)pl_le(o+6)+(right?19:-13);
  if(x<0 || x>=6*256)return 0x3ee59;
  *s=(struct shot25){.pc=0xeed7,.x=x,.y=o[9]-28,.dx=right?5:-5};
  return 0;
}

/* Tick existing children before publishing the next spawn. The scheduler
 * caches horizontal distance before player motion; the victim's pose and
 * pad used at $3EF37 are current. */
static inline unsigned shot25_step(struct shot25 *s,struct attack_batch *b,
                                   unsigned old_x,const struct player *p,uint16_t pad)
{
  if(!s->pc)return 0;
  if(p->obj[4])return 0x30000u+s->pc;
  if(s->pc==0xeed7){s->pc=0xeef8;return 0;}
  if(s->pc!=0xeef8)return 0x30000u+s->pc;
  int x=(int)s->x+s->dx;
  if(x<0 || x>=6*256)return 0x3eef8;
  /* Static level-one columns, normal filter. Dynamic columns stop. */
  struct player sample={0};
  struct move_context contact;
  sample.obj[0]=1;sample.obj[3]=x>>8;sample.obj[6]=(uint8_t)x;sample.obj[9]=s->y;
  if(!terrain_query(&sample,&contact))return 0x3ef00;
  unsigned tile=sample.terrain;
  unsigned d=old_x>(unsigned)x?old_x-x:(unsigned)x-old_x;
  int blocked=tile==2 || tile==3 || tile==5 || tile==6 || tile==8 || tile==9;
  if(!blocked && !world_queue_attack(b,0x25,d,0))return 0x3ef0c;
  s->x=x;s->distance=d;s->terrain=tile;
  s->attr=(s->y==223 || (x>=0x390 && x<=0x3d0))?32:50;
  if(blocked || world_attack(0x25,d,0,p,pad))s->pc=0;
  return 0;
}
#endif
