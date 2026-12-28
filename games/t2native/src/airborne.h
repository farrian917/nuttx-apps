#ifndef T2_AIRBORNE_H
#define T2_AIRBORNE_H
#include "world.h"

/* $103F6: alignment can move across a page seam independently of velocity. */
static int air_adjust_page(uint8_t *o,int x,int y)
{
  if(x-o[6]>=128 || o[6]-x>=128)
    {
      o[30]|=128;
      if(!move_page(o,x>o[6]?3:5))return 0;
    }
  if(y-o[9]>=128 || o[9]-y>=128)
    {
      o[30]|=128;
      if(!move_page(o,y>o[9]?4:2))return 0;
    }
  return o[3]!=255;
}

/* $109D8: D0.W is the post-gravity velocity from $10962. The terrain
 * query precedes animation selection; c->layer is the gap in 8px rows.
 * Return the continuation so that ordinary movement still runs once. */
static unsigned player_descend(struct player *p,const struct behavior_env *env,
                               const struct move_context *c,const uint8_t *bank)
{
  uint8_t *o=p->obj;
  unsigned vy=pl_le(o+13),t=p->terrain,event=0x12;
  if(!vy || vy>=0x8000 || !t || t>=128 || t==0x24 || t==0x22 ||
     (t&0xf0)==0x50)return BEHAVIOR_MOVE;

  /* Platform contacts jump directly to $10B14, bypassing floor snap. */
  if(t!=0x23 && t!=0x38 && t!=0x39)
    {
      if((o[29]&2) && (t==0x14 || t==0x15 || t==0x31))return BEHAVIOR_MOVE;
      if(((o[29]&4) || (o[22]&16)) &&
         (uint16_t)(pl_le(o+9)+o[14]+1)<env->jump_y)return BEHAVIOR_MOVE;

      /* ADD.B then ADDX.B: include the fractional Y carry in the test. */
      unsigned rem=(o[9]+1)&7;
      unsigned travel=rem+o[14]+((o[8]+o[13])>>8);
      if((travel>>3)<c->layer)return BEHAVIOR_MOVE;
      o[14]=c->layer?8*c->layer-rem:0;
      o[13]=o[8]=0;
      o[29]&=~4u;

      /* $10B28 / $10B50 move vertically before the temporary alignment
       * row. Restore the original animation row before forcing the event. */
      if(t==0x14 || t==0x15 || t==0x1c || t==0x1d)
        {
          int mirror=t==0x15 || t==0x1d;
          event=mirror?0x28:0x27;
          o[11]=o[12]=0;
          unsigned next=player_move(p,c);
          if(next)return next;
          uint8_t row=o[20],x=o[6],y=o[9];
          o[20]=mirror?3:0;
          behavior_align(p,mirror?6:5,env->stage);
          o[20]=row;
          if(!air_adjust_page(o,x,y))return MOVE_BAD_PAGE;
        }
    }
  /* $10B18 and $10B20 each force one untimed $F3D6 transition. */
  for(unsigned i=0;i<2;i++)
    if(!world_event(p,bank,event))return BEHAVIOR_INVALID;
  return BEHAVIOR_MOVE;
}
#endif
