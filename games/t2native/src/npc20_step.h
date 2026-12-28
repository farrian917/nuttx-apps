#ifndef T2_NPC20_STEP_H
#define T2_NPC20_STEP_H
#include "npc20.h"
#include "shot25.h"

/* One scheduled slot. Caller is the bank-relative top return word,
 * supplied by the script owner, not inferred from the current phase. */
struct npc20_slot
{
  uint8_t obj[75],event,flag70,stage,value,terrain,contact,flag4e;
  uint16_t caller,player_x;
  struct shot25 shot;
};

/* $01 ends this dispatch. Store the resume PC, not the opcode PC. */
static inline unsigned npc20_yield(struct npc20_slot *n,unsigned pc,unsigned event)
{
  script_word(n->obj+38,pc);
  n->event=event;
  return 0;
}

/* The scheduler supplies object flags, cached distance and terrain.
 * Follow same-dispatch branches up to the next yield or unported PC. */
static inline unsigned npc20_caller(struct npc20_slot *n,uint8_t y,unsigned pc)
{
  uint8_t *o=n->obj;
  unsigned d=pl_le(o+31),walk=(o[28]&16)?4:3;
  unsigned sp=pl_le(o+46),stop;
  if(n->caller)return 0x30000+pc;
  switch(pc)
    {
      case 0xed71:
        if(o[28]&1)return 0x3f3ad;
        if(d>95)return npc20_yield(n,0xed38,walk);
        goto check_turn;
      case 0xeda2:
        stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
        if(stop!=0x394af)return stop;
        if(o[30]&8)return 0x388e5;
        return npc20_yield(n,0xeda8,2);
      case 0xeda8:
        stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
        if(stop!=0x394af)return stop;
        if(d>29)goto turn;
        if(o[28]&1)return 0x3f3ad;
        return npc20_yield(n,0xed82,2);
      case 0xed5d:
        if(n->terrain==19)return 0x3ede7;
        stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
        if(stop!=0x394af)return stop;
        if(o[30]&8)return 0x388e5;
        if(d<=29)return npc20_yield(n,0xed82,2);
        if(sp>0xfffd)return 0x3ed6c;
        script_word(o+46,sp+2);n->caller=0xed6f;
        return 0x3ee49;
      case 0xed82:
        if(!(o[28]&8))goto select;
        script_word(o+38,0xed87);o[42]=o[43]=0;
        /* fall through */
      case 0xed87:
        if(n->terrain==19)return 0x3ede7;
        n->event=walk;
        if(o[28]&1)return 0x3f3ad;
        stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
        if(stop!=0x394af)return stop;
        if(o[30]&8)return 0x388e5;
        if(o[42]<3)o[42]++;
        else script_word(o+38,0xed98);
        return 0;
      case 0xed98:
select:
        if(d<=19)goto evade;
        if(sp>0xfffd)return 0x3ed9d;
        script_word(o+46,sp+2);n->caller=0xeda0;
        return 0x3ee9b;
      case 0xedc3:
        if(n->terrain==19)return 0x3ede7;
        if(o[30]&8)return 0x388e5;
        if(d>50)goto turn;
        if(o[28]&1)return 0x3f3ad;
        stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
        if(stop!=0x394af)return stop;
        goto retreat;
      case 0xedd8:
        stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
        if(stop!=0x394af)return stop;
        if(n->contact)return 0x3ee08;
evade:
        if(n->terrain==2 || n->terrain==3 || n->terrain==5 || n->terrain==6)
          return npc20_yield(n,0xed82,2);
retreat:
        return npc20_yield(n,pc==0xedc3?0xedd8:0xedc3,
                           (o[35]&15)<2?2:3+(o[35]&1));
      default:return 0x30000+pc;
    }
check_turn:
  stop=npc20_contact(o,n->player_x,y,n->flag70,n->stage,n->value);
  if(stop!=0x394af)return stop;
turn:
  /* $39473: only inline the immediate return. */
  if((o[28]&8) && !n->flag4e && (o[28]&64))return 0x39482;
  return npc20_yield(n,0xed5d,2);
}

static inline unsigned npc20_step(struct npc20_slot *n,struct attack_batch *b,
                                  uint8_t player_y)
{
  uint8_t *o=n->obj;
  if(!o[0])return 0;
  unsigned pc=pl_le(o+38),sp=pl_le(o+46);
  if(o[0]!=0x20)return 0x30000+pc;
  if(pc>=0xed00 && pc<0xee00)
    {
      unsigned next=npc20_caller(n,player_y,pc);
      if(next!=0x3ee49 && next!=0x3ee9b)return next;
      pc=next&65535;sp=pl_le(o+46);
    }
  /* Wind-up before the projectile creation at $3EE59. */
  if(pc==0xee49 || pc==0xee4a || pc==0xee51 || pc==0xee52)
    {
      if(pc==0xee49 || pc==0xee51)
        {
          script_word(o+38,pc+1);o[42]=o[43]=0;
        }
      n->event=pc<0xee51?30:23;
      if(o[30]&8)return 0x388e5;
      unsigned stop=npc20_contact(o,n->player_x,player_y,n->flag70,n->stage,n->value);
      if(stop!=0x394af)return stop;
      if(o[42]<(pc<0xee51?5:10))o[42]++;
      else script_word(o+38,pc<0xee51?0xee51:0xee59);
      return 0;
    }
  if(pc==0xee59)
    {
      unsigned stop=shot25_spawn(&n->shot,o);
      if(stop)return stop;
      pc=0xee82;
    }
  if(pc<=0xee93)
    return npc20_phase_at(o,pc,&n->event,n->player_x,player_y,n->flag70,n->stage,n->value);

  /* $06 pops a return word. Both known callers then execute $C2,$01
   * in this dispatch. Leave unfamiliar stack contexts untouched. */
  if(pc==0xee9a || pc==0xeec5 || (pc==0xee9b && o[9]!=player_y))
    {
      if(sp<2 || n->caller!=(pc==0xee9a?0xed6f:0xeda0))return 0x30000+pc;
      script_word(o+46,sp-2);
      script_word(o+38,n->caller+2);
      n->caller=0;n->event=2;
      return 0;
    }

  unsigned start,limit,end;
  switch(pc)
    {
      case 0xee9b: case 0xeea1: case 0xeea2:
        start=0xeea1;limit=3;end=0xeea9;n->event=11;break;
      case 0xeea9: case 0xeeaa:
        start=0xeea9;limit=5;end=0xeeb1;n->event=23;break;
      case 0xeeb1:
        if(!world_queue_attack(b,0x20,pl_le(o+31),o[28]))return 0x3eeb1;
        /* fall through */
      case 0xeebd: case 0xeebe:
        start=0xeebd;limit=60;end=0xeec5;n->event=12;break;
      default:return 0x30000+pc;
    }
  if(pc!=start+1)
    {
      script_word(o+38,start+1);
      o[42]=o[43]=0;
    }
  /* $79 precedes $05 only during the first melee pose. */
  if(start==0xeea1 && (o[30]&8))return 0x388e5;
  unsigned next=npc20_contact(o,n->player_x,player_y,n->flag70,n->stage,n->value);
  if(next!=0x394af)return next;
  if(o[30]&8)return 0x388e5;
  if(o[42]<limit)o[42]++;
  else script_word(o+38,end);
  return 0;
}
#endif
