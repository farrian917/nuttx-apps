#ifndef T2_PLAYER_STATE_INCLUDED
#define T2_PLAYER_STATE_INCLUDED
#include "rom_logic.h"

/* ROM 2F75E896, player bank $03. Data window $30000..$57fff.
 * Object is byte-addressed like A5. Object words are little endian,
 * transitions and state offsets are big endian. */
#define PLAYER_BYTES 0x28000u
struct player
{
  uint8_t obj[56];
  uint8_t prev,latch,mode,terrain,cmd,event;
};
static inline unsigned pl_le(const uint8_t *p){return p[0]+256u*p[1];}
static inline unsigned pl_be(const uint8_t *p){return 256u*p[0]+p[1];}

/* $F82C and $F34C. $FFFF means no transition for this event. */
static unsigned pl_transition(const struct player *p,const uint8_t *bank,
                              unsigned event,int apply)
{
  const uint8_t *o=p->obj;
  const unsigned base=pl_le(o+15);
  unsigned key=bank[pl_le(o+48)+event];
  if(key>=bank[base])return 0xffff;
  unsigned slot=bank[base+key];
  if(slot==255)return 0xffff;
  unsigned row=(base+bank[base+1]+8u*o[20])&65535;
  int offset=pl_be(bank+row+4);
  /* $F452 uses ADDA.W whereas $F372 uses ADDA.L. */
  if(apply && offset>=32768)offset-=65536;
  return pl_be(bank+0x17a56+offset+2*slot);
}

/* $F532..$F82A. Resolve in ROM priority order, not button order. */
static uint8_t player_select(struct player *p,const uint8_t *bank,uint16_t pad)
{
  uint8_t *o=p->obj;
  uint16_t vx=pl_le(o+11);
  uint8_t c=t2_action(pad,o[35],p->terrain,&p->latch,&vx);
  o[11]=(uint8_t)vx;o[12]=vx>>8;
  int special=(o[35]&240)==64;
  if(special && p->mode && !(o[30]&4) && o[21]!=2)c|=64;
  p->cmd=c;
  int skip=0;
#define TRY_EVENT(e) do { if(pl_transition(p,bank,(e),0)!=0xffff)return (e); } while(0)
  if(c&128)
    {
      if(!(o[54]&240))
        {
          if(!(p->prev&128))TRY_EVENT(0x1a);
        }
      else if(c&64)skip=1;
      else TRY_EVENT(7);
    }
  if((c&64) && !skip)
    {
      switch(p->mode ? o[54]&15 : 0)
        {
        case 0: if(!(p->prev&64))TRY_EVENT(0x19); break;
        case 1: TRY_EVENT(0x15); break;
        case 2: case 3: TRY_EVENT(0x13); break;
        case 4:
          if(special && (o[30]&4))break;
          if(special && o[21]!=2){o[30]|=4;o[18]=32;}
          TRY_EVENT(0x18);break;
        }
    }
  if(c&32)TRY_EVENT(9);
  static const uint8_t mask[]={9,10,6,5,8,4,1,2,1,2,8,4};
  static const uint8_t ev[]={15,14,16,17,35,36,34,33,4,3,5,6};
  c&=15;
  for(unsigned i=0;i<sizeof mask;i++)
    if((i>=4 && i<8) ? c==mask[i] : (c&mask[i])==mask[i])TRY_EVENT(ev[i]);
#undef TRY_EVENT
  return 2;
}

/* $F25A..$F34A. 0 wait, 1 entered, 2 return to the outer script,
 * -1 invalid bank/table. Never follow malformed fallback loops. */
/* Script opcode $43 ($F3D6) uses the same lookup without timing or chaining. */
static int player_enter(struct player *p,const uint8_t *bank,int timed)
{
  uint8_t *o=p->obj;
  if(o[0]!=1 || o[17]!=3)return -1;
  if(timed && p->event==255)return 0;
  if(timed)o[18]+=2;
  unsigned t=pl_transition(p,bank,p->event,1);
  if(t==0xffff)t=pl_transition(p,bank,2,1);
  if(t==0xffff)return -1;
  unsigned base=pl_le(o+15);
  unsigned index=(bank[base]+2*(t>>8)-2)&255;
  unsigned dest=pl_be(bank+base+index);
  const uint8_t *row=bank+((dest+bank[dest+1]+8*(t&255))&65535);
  if(timed && o[18]<row[2])return 0;
  o[2]=row[0];o[1]=row[1];o[16]=dest>>8;o[15]=(uint8_t)dest;
  o[35]=row[7];o[20]=(uint8_t)t;o[18]=0;
  if(!(o[29]&128))o[21]=(row[3]&63)+1;
  if(timed && !row[2]){o[18]=64;return 2;}
  return 1;
}
static int player_advance(struct player *p,const uint8_t *bank)
{
  return player_enter(p,bank,1);
}

/* First observed player at $FF2BBB, entry to $F532, reference frame 865. */
static inline struct player player_seed(void)
{
  return (struct player){.terrain=1,.obj={
    0x01,0x0a,0x48,0x02,0x00,0x00,0xff,0x02,
    0x00,0xdf,0x00,0x00,0x00,0x00,0x00,0x7e,
    0x03,0x03,0x00,0x00,0x00,0x00,0x20,0x00,
    0x00,0x01,0x00,0xc8,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0xff,0xff,0xb5,0xa8,
    0x00,0x00,0x00,0x00,0x00,0x00,0x36,0x38,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
  }};
}

static inline uint8_t player_input(unsigned n)
{
  static const uint8_t pads[]={0,8,24,8,40,4,36,64,2,1,0,9,10,5,6,0};
  return pads[(n/16)%sizeof pads];
}

/* Single selection + timed entry; the enclosing script owns re-entry. */
static inline int player_tick(struct player *p,const uint8_t *bank,uint16_t pad)
{
  p->event=player_select(p,bank,pad);
  int result=player_advance(p,bank);
  p->prev=p->cmd;
  return result;
}
#endif
