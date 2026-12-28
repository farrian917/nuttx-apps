#ifndef T2_NPC20_H
#define T2_NPC20_H
#include <stdint.h>

/* $3F131. Return the next script address. Only $394AF is a plain
 * return; do not silently skip either unported continuation. */
static inline unsigned npc20_check(uint8_t *o,uint8_t player_y,
                                   uint8_t flag70,uint8_t stage,uint8_t value)
{
  o[41]=value; /* $FF28CF */
  if(flag70 && o[4]==stage)return 0x3f13f; /* $FF2B35 */
  if(player_y<o[9] || !o[41])return 0x394af;
  return 0x3f15a;
}

/* $3F15A: distance was cached before player motion, but the direction
 * comparison reads the current full X word. Only type $20 variant 1. */
static inline unsigned npc20_contact(uint8_t *o,uint16_t x,uint8_t y,
                                     uint8_t flag70,uint8_t stage,uint8_t value)
{
  unsigned pc=npc20_check(o,y,flag70,stage,value);
  if(pc!=0x3f15a || x==0xffff)return pc;
  unsigned d=o[31]+256u*o[32],nx=o[6]+256u*o[7];
  if(d<=6 || d>23 || value<0x15 || value>0x18)return 0x394af;
  if((value&1)?x<nx:x>nx)return 0x394af;
  if(value>=0x17)return 0x3f1fd;
  return o[50]==1?0x3f1b6:0x3f19d;
}

/* One object dispatch, not one display refresh. pc is bank-relative.
 * Zero means yielded; otherwise return the exact handoff address.
 * The inlined call returns with the script stack balanced. */
static inline unsigned npc20_phase_at(uint8_t *o,uint16_t pc,uint8_t *event,uint16_t x,
                                   uint8_t player_y,uint8_t flag70,
                                   uint8_t stage,uint8_t value)
{
  if(pc<0xee82 || pc>0xee93)return 0x30000u+pc;
  unsigned offset=pc-0xee82;
  if((offset&7)>1)return 0x30000u+pc;
  if(!(offset&7))
    {
      o[38]=(uint8_t)(pc+1);o[39]=0xee;
      o[42]=o[43]=0;
    }
  *event=(offset/8==1)?12:2;
  unsigned next=npc20_contact(o,x,player_y,flag70,stage,value);
  if(next!=0x394af)return next;
  if(o[30]&8)return 0x388e5;
  /* $82 increments on ten yields and advances on the eleventh. */
  if(o[42]<10)o[42]++;
  else {o[38]=(uint8_t)(0x8a+(offset&~7u));o[39]=0xee;}
  return 0;
}
/* Diagnostic phase probe: without player X, stop before the strike test. */
static inline unsigned npc20_phase(uint8_t *o,uint16_t pc,uint8_t *event,
                                   uint8_t y,uint8_t flag70,uint8_t stage,uint8_t value)
{
  return npc20_phase_at(o,pc,event,0xffff,y,flag70,stage,value);
}
#endif
