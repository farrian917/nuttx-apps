#ifndef T2_BEHAVIOR_INCLUDED
#define T2_BEHAVIOR_INCLUDED
#include "player.h"

/* Player only. ROM addresses label continuations; never execute them.
 * jump_y is A5+$3a, beyond the original 56-byte comparison window. */
struct behavior_env
{
  uint16_t jump_y;
  uint8_t directions,stage,request,ba,bb;
};
enum behavior_exit {
  BEHAVIOR_RETURN=0, BEHAVIOR_MOVE=0xfa4c, BEHAVIOR_AIR=0x109d8,
  BEHAVIOR_PAGE=0x103f6, BEHAVIOR_TERRAIN=0xebc6,
  BEHAVIOR_OBJECT=0x128c4, BEHAVIOR_VECTOR=0x10f26,
  BEHAVIOR_INVALID=0xffffffffu
};

static inline unsigned behavior_target(unsigned h)
{
  /* 72 big-endian relative words at $F8CC, revision 2F75E896. */
  static const uint16_t offsets[]={
    0x0124,0x1096,0x013a,0x0142,0x095c,0x0a92,0x0a38,0x1024,
    0x0124,0x08fe,0x0cc0,0x1852,0x0120,0x0120,0x0120,0x08b8,
    0x08b8,0x1056,0x1066,0x0f9a,0x0fc0,0x0886,0x08a4,0x087c,
    0x089a,0x0890,0x08ae,0x1852,0x0120,0x0120,0x0120,0x0120,
    0x1056,0x1066,0x0120,0x1852,0x0120,0x0120,0x0120,0x0120,
    0x0120,0x0120,0x0120,0x1852,0x0120,0x0120,0x0120,0x0120,
    0x0120,0x0120,0x0120,0x1852,0x0120,0x0120,0x0120,0x0120,
    0x15dc,0x15e8,0x15f4,0x1600,0x160c,0x1618,0x1624,0x1630,
    0x0120,0x0120,0x0120,0x1852,0x0120,0x0120,0x0120,0x0120
  };
  if(!h)return BEHAVIOR_MOVE;
  if(h>sizeof offsets/sizeof offsets[0])return BEHAVIOR_INVALID;
  return 0xf8ccu+offsets[h-1];
}

static inline void behavior_velocity(uint8_t *o,uint16_t x,uint16_t y)
{
  o[11]=(uint8_t)x;o[12]=x>>8;o[13]=(uint8_t)y;o[14]=y>>8;
}

/* $101CA/$10228/$10304/$1035E. Match the ROM's signed nearest
 * 8-pixel Y and 32-pixel X corrections before its page checks. */
static void behavior_align(struct player *p,unsigned h,uint8_t stage)
{
  uint8_t *o=p->obj;
  int mirror=h==6 || h==7;
  int down=h==7 || h==10;
  int y=o[9],x=o[6];
  behavior_velocity(o,0,0);
  if(p->terrain==(mirror ? 0x1d : 0x1c))y+=down ? 1 : -1;
  else
    {
      int target=1+(down ? 2 : -2)*(o[20]&3);
      y+=((target-y+4)&7)-4;
    }
  o[9]=(uint8_t)y;
  int r=o[9]&31;
  int target;
  if(mirror)
    {
      target=(stage==9 ? 14 : 16)-r;
      if(stage==9 && r==31)target=16;
    }
  else target=r+(stage==6 ? 14 : stage==9 && o[4]==4 ? 25 : 16);
  o[6]=(uint8_t)(x+((target-x+16)&31)-16);
}

/* $F880 through the first shared dependency of the selected handler.
 * Return the continuation explicitly: it is NOT a completed physics tick. */
static unsigned player_dispatch(struct player *p,struct behavior_env *e)
{
  uint8_t *o=p->obj;
  unsigned h=o[21];
  if(!o[0])return BEHAVIOR_RETURN;
  if(o[0]!=1 || h>72)return BEHAVIOR_INVALID;
  if(!o[27])o[30]|=8; /* $1272A returns early for the player */
  uint16_t vx=pl_le(o+11),vy=pl_le(o+13);
  int rising=vy>=0x8000;
  switch(behavior_target(h))
    {
    case 0xfa4c: case 0xf9ec: return BEHAVIOR_MOVE;
    case 0xf9f0: vx=vy=0;break;
    case 0xfa06: vx=0xfe00;vy=0;break;
    case 0xfa0e: vx=0x0200;vy=0;break;
    case 0x10962:
      t2_air(e->directions,&vx,&vy);
      behavior_velocity(o,vx,vy);
      return rising ? BEHAVIOR_MOVE : BEHAVIOR_AIR;
    case 0x10866: case 0x1088c: case 0x108f0:
      p->latch=1;
      if(!vy)
        {
          e->jump_y=pl_le(o+9);
          if(p->terrain==0x3f)o[29]|=4;
        }
      o[21]=2;
      if(h==8)vy=0xfc00;
      else {vx=h==20 ? 0xfd00 : 0x0300;vy=0xfdb0;}
      break;
    case 0x10922: vy=0xfd00;break;
    case 0x10932: vy=0x0300;break;
    case 0x10184:return BEHAVIOR_RETURN;
    case 0x10148: case 0x10152: case 0x1015c:
    case 0x10166: case 0x10170: case 0x1017a:
      e->request=h-1;return BEHAVIOR_RETURN;
    case 0x101ca: case 0x10228: case 0x10304: case 0x1035e:
      behavior_align(p,h,e->stage);return BEHAVIOR_PAGE;
    case 0x1058c:o[21]=o[12]=0;return BEHAVIOR_TERRAIN;
    case 0x1111e:e->ba=e->bb=0;return BEHAVIOR_OBJECT;
    default:
      if(h>=57 && h<=64)
        {
          static const int8_t delta[]={0,7,7,7,0,-7,-7,-7};
          behavior_velocity(o,delta[h-57]*256,delta[(h-57+6)%8]*256);
          if(o[30]&1)return BEHAVIOR_VECTOR;
          o[0]=0;return BEHAVIOR_RETURN;
        }
      return BEHAVIOR_INVALID;
    }
  behavior_velocity(o,vx,vy);
  return BEHAVIOR_MOVE;
}
#endif
