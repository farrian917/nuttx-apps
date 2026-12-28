#ifndef T2_MOVE_H
#define T2_MOVE_H
#include "behavior.h"

/* Player (type 1), ROM CRC 2F75E896. Caller supplies terrain probes
 * $FF2728..2B; $272A is p->terrain. $10776 consumes link in D0.B. */
struct move_context { uint8_t surface,layer,link; };
enum { MOVE_LINK=0x10776, MOVE_BAD_PAGE=0xffffffffu };

/* $FDFA / $EA2A. $FF26AA=$17879 on this level. Each row is bytes
 * 2..7 of the referenced record: area, XY, up, right, down, left. */
static inline int move_page(uint8_t *o,unsigned direction)
{
  static const uint8_t pages[][6]={
    {0,0,255,1,255,255},
    {0,1,255,2,255,0},
    {0,2,255,3,255,1},
    {0,3,255,4,255,2},
    {0,4,255,5,255,3},
    {0,5,255,255,255,4},
    {1,0,255,7,255,255},
    {1,1,255,255,255,6},
    {2,0,255,255,255,255},
    {3,0,255,255,255,255},
    {4,0,255,255,255,255},
  };
  if(o[3]==255)return 1;
  if(o[3]>=sizeof pages/sizeof pages[0])return 0;
  unsigned page=pages[o[3]][direction];
  o[3]=page;
  if(page!=255)
    {
      o[4]=pages[page][0];o[7]=pages[page][1]&15;o[10]=pages[page][1]>>4;
    }
  return 1;
}

/* $FB08: called twice for vertical alignment. */
static inline unsigned move_pass(struct player *p,uint8_t layer)
{
  uint8_t *o=p->obj;
  unsigned t=p->terrain;
  uint16_t vx=pl_le(o+11),vy=pl_le(o+13);
  if(!(vx|vy) || o[0]==255)return 0;
  int left=vx>=0x8000;
  int gate=left ? t==8 || (t==0x36 && !(o[22]&16)) :
                  t==9 || (t==0x37 && !(o[22]&16));
  if((vx && !vy && gate) || (!(o[29]&1) && vy>=0x8000 && t==10))
    {
      o[21]=0;
      return MOVE_LINK;
    }
  if(!(o[29]&1))
    {
      if(left ? (t==2 || t==0x38 || t==5 || t==0x17 || t==8 || t==0x36) :
                (t==3 || t==0x39 || t==6 || t==0x16 || t==9 || t==0x37))vx=0;
      if(vy<0x8000 && !layer && t==0x1f)vy=0;
      behavior_velocity(o,vx,vy);
    }
  uint8_t oldx=o[6],oldy=o[9];
  uint16_t x=pl_le(o+5),y=pl_le(o+8);
  t2_integrate(&x,&y,vx,vy);
  o[5]=(uint8_t)x;o[6]=x>>8;o[8]=(uint8_t)y;o[9]=y>>8;
  /* Absolute low-byte difference with bit 7 set indicates page wrap. */
  if(oldx-o[6]>=128 || o[6]-oldx>=128)
    {
      o[30]|=128;
      if(!move_page(o,oldx>o[6]?3:5))return MOVE_BAD_PAGE;
    }
  if(oldy-o[9]>=128 || o[9]-oldy>=128)
    {
      o[30]|=128;
      if(!move_page(o,oldy>o[9]?4:2))return MOVE_BAD_PAGE;
    }
  if(o[3]==255)o[0]=0;
  return 0;
}

static unsigned player_move(struct player *p,const struct move_context *c)
{
  /* Nonzero entries of the ROM byte table at $47B8E. */
  static const uint8_t skip[256]={ [0]=1,[7]=1,[20]=1,[21]=1,[28]=1,[29]=1,
    [30]=1,[35]=1,[56]=1,[57]=1,[60]=1,[61]=1 };
  uint8_t *o=p->obj;
  if(o[0]!=1 || o[3]>=11)return MOVE_BAD_PAGE;
  if(o[21]!=2)
    {
      int rem=o[6]&7;
      if(p->terrain==7)o[12]=8-rem;
      int back=p->terrain==0x3d && rem;
      if(back)o[12]=(uint8_t)-rem;
      if(!(back && (o[21]==5 || (o[29]&2))) && o[14]<128 && (o[9]&7)!=7 &&
         !c->layer && !skip[c->surface])
        {
          o[14]=(uint8_t)-((o[9]+1)&7);
          unsigned exit=move_pass(p,c->layer);
          if(exit)return exit;
          o[13]=o[14]=0;
        }
    }
  return move_pass(p,c->layer);
}
#endif
