#ifndef T2_PLAYER_SCRIPT_H
#define T2_PLAYER_SCRIPT_H
#include "terrain.h"

struct player_script
{
  uint8_t timer,held; /* $FF26A6..7 */
  uint8_t pending71,active71;
  uint8_t saved[7]; /* $FF2B29..2F */
};

/* $3EEC6: script flag $71 is a bit, not a counted queue. */
static inline void script_signal71(struct player_script *s)
{
  s->pending71=1;
}

static inline void script_word(uint8_t *dst,unsigned value)
{
  dst[0]=(uint8_t)value;dst[1]=(uint8_t)(value>>8);
}

/* $3A8F3 calls $396C8. Keep its return address ($A8F6) implicit:
 * the two yields suspend the call, not the rest of the player tick. */
static const uint8_t script_fields71[]={15,16,20,21,13,14,35};
static void script_start71(struct player_script *s,struct player *p)
{
  uint8_t *o=p->obj;
  s->pending71=0;s->active71=1;
  for(unsigned i=0;i<sizeof script_fields71;i++)s->saved[i]=o[script_fields71[i]];
  script_word(o+46,pl_le(o+46)+2);
  o[29]|=0x80;
  p->event=2;
  script_word(o+38,0x97de);
}

static void script_pose71(struct player *p)
{
  uint8_t *o=p->obj;
  int facing=(o[28]&0x20)!=0;
  script_word(o+15,facing?0x037e:0x02f5);
  o[20]=0;p->event=2;
  script_word(o+38,facing?0x97eb:0x97f8);
}

/* $397F9: force the pose first, then restore only the seven saved bytes.
 * Sprite and animation timer from $F3D6 survive the restore. */
static unsigned script_finish71(struct player_script *s,struct player *p,
                                const uint8_t *bank)
{
  uint8_t *o=p->obj;
  p->event=0x25;
  if(player_enter(p,bank,0)<0)return 0xf3d6;
  for(unsigned i=0;i<sizeof script_fields71;i++)o[script_fields71[i]]=s->saved[i];
  o[29]&=0x7f;
  script_word(o+46,pl_le(o+46)-2);
  s->active71=0;
  return 0;
}

/* $3A91E/$3A9F1: terrain event tables $174C1 and $17551, CRC 2F75E896. */
static const uint8_t script_events[2][64]={
    {
      8,8,8,8,8,8,8,8,31,32,30,8,8,8,8,8,
      8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
      8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
      8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
    },
    {
      8,18,18,18,29,18,18,18,31,32,30,18,18,18,18,18,
      10,11,13,12,39,40,18,18,10,11,13,12,39,40,18,18,
      18,18,18,18,18,18,18,8,18,18,18,18,18,18,18,18,
      10,13,11,12,8,18,18,18,18,18,10,18,18,18,18,18,
    },
};

/* Native specialization of $11706 for the normal level-one player script.
 * Stop at unported script branches. */
static unsigned script_select(struct player *p,struct player_script *s,const uint8_t *bank,
                              unsigned pad,const struct move_context *c)
{
  uint8_t *o=p->obj;
  unsigned pc=pl_le(o+38),tile=p->terrain;
  if(pc==0x97de || pc==0x97eb || pc==0x97f8)
    {
      if(!s->active71)return 0x30000+pc;
      if(pc==0x97de){script_pose71(p);return 0;}
      unsigned stop=script_finish71(s,p,bank);
      if(stop)return stop;
      goto resume;
    }
  if(pc==0xa8aa)
    {
      /* First $05 allocates the first script stack for the level-one player. */
      if(!o[25]){o[25]=1;script_word(o+46,0x3836);}
      pc=0xa8b2;
    }
  if(pc==0xaab3 || pc==0xa8b2)
    {
      o[30]&=~2; /* $65 */
      o[42]=o[43]=0; /* $84 */
      o[38]=0xb5;o[39]=0xa8;
    }
  else if(pc!=0xa8b5)return 0x30000+pc;
  if(s->pending71){script_start71(s,p);return 0;}
resume:
  if(tile>=64 || tile==7 || tile==0x3d || tile==0x3c)return 0x3aafb;
  if(tile==0x1e)return 0x3aab6;
  if(tile==0x1f)return 0x3aaf5;
  if(o[21]==0x12)return 0x3ab6a;
  if(o[21]!=2)
    {
      if(!c->layer && ((tile==0x30 && (pad&2)) || (tile==0x32 && (pad&1))))
        return 0x3a98a;
      unsigned event=script_events[!c->layer][tile];
      if(pl_transition(p,bank,event,0)!=0xffff && event!=0x1d)
        {
          if((pad&4) && (event==12 || event==13))return 0x3aa04;
          p->event=event;
          goto yield;
        }
    }
  p->event=player_select(p,bank,pad); /* $68 -> $F528 */
yield:
  if(tile==0x29)return 0x3ab7e;
  if(c->surface==0x16 || c->surface==0x17)return 0x3aa5f;
  o[38]=0xb3;o[39]=0xaa; /* $3AAB2: yield, resume at $3AAB3 */
  return 0;
}

/* $F1E0..$F258. $F346 branches back inside this tick, before dispatch.
 * Do not consume a second pad sample or update the previous command here. */
static unsigned player_script_tick(struct player *p,struct player_script *s,
                                   const uint8_t *bank,uint16_t pad,
                                   struct move_context *contact,int *result)
{
  uint8_t *o=p->obj;
  *result=0;
  for(unsigned pass=0;pass<32;pass++)
    {
      if(o[0]!=1)return 0x11706;
      p->event=p->cmd=0;
      if(o[3]==255){o[0]=0;return 0;}
      if(!terrain_query(p,contact))return 0xebc6;
      unsigned stop=script_select(p,s,bank,pad,contact);
      if(stop)return stop;
      if((uint16_t)(pl_le(o+38)-0xa689)<0x8000)
        {
          if(!(p->cmd&0xc0))s->held=0;
          if(s->timer && (s->timer!=1 || !s->held))s->timer--;
        }
      *result=player_advance(p,bank);
      if(*result<0)return BEHAVIOR_INVALID;
      if(*result!=2)return 0;
    }
  return 0xf346; /* malformed zero-duration cycle */
}
#endif
