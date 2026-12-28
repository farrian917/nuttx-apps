#ifndef T2_ENCOUNTER_H
#define T2_ENCOUNTER_H
#include "npc20_step.h"
#include "game_rng.h"

/* Level-one script $4D743, slot descriptor $65. One live slot. */
static int encounter_spawn(struct npc20_slot *n,const uint8_t *rom)
{
  const uint8_t *cmd=rom+0x4d743,*dir=rom+0x139e2;
  if(n->obj[0] || cmd[0]!=0x37 || cmd[1]!=0x65)return 0;
  const uint8_t *d=dir+pl_be(dir+2*cmd[1]);
  if(d[0]!=32 || d[5]!=4 || pl_be(d+9)!=0xecb8)return 0;
  *n=(struct npc20_slot){0};
  uint8_t *o=n->obj;
  o[0]=d[0];script_word(o+1,pl_be(d+1));script_word(o+15,pl_be(d+3));
  o[17]=d[5];o[20]=d[6];o[22]=d[7];o[27]=d[8];
  script_word(o+38,pl_be(d+9));script_word(o+48,pl_be(d+11));
  o[50]=cmd[5];o[51]=cmd[6];o[54]=d[13];o[62]=d[14];
  o[36]=o[37]=255;
  return 1;
}

/* Opening slice of the level script ($12952). One call per player update,
 * excluding nested animation re-entry. Only the first enemy is supported. */
struct opening_script
{
  uint16_t pc,round;
  uint8_t flags,count,limit;
};

static unsigned opening_tick(struct opening_script *s,struct npc20_slot *n,
                             const uint8_t *rom)
{
  switch(s->pc)
    {
      case 0xd667: /* $4D695, $4D699 */
        s->count=0;s->limit=1;s->pc=0xd6a9;break;
      case 0xd6a9:s->pc=0xd6b7;break;
      case 0xd6b7:s->round++;s->pc=0xd6da;break;
      case 0xd6da:s->pc=0xd6e6;break;
      case 0xd6e6:
        if(s->round>=50)s->limit=2;
        if(s->round>=150)s->limit=3;
        s->pc=0xd733;break;
      case 0xd733:
        /* $47 tests flag 1. $1E compares bytes for equality, not >=. */
        if(!(s->flags&2) && s->count!=s->limit)
          {
            /* Reused slots retain the hold word and direction until
             * overwritten. */
            unsigned hold=pl_le(n->obj+42),dir=n->obj[35];
            if(!encounter_spawn(n,rom))return 0x4d743;
            script_word(n->obj+42,hold);n->obj[35]=dir;
            s->flags|=2;s->count++;
          }
        s->pc=0xd751;break;
      /* Other slots and trigger checks consume a dispatch each even
       * when the opening slot is occupied. No extra actors scheduled. */
      case 0xd751:case 0xd76f:case 0xd78d:case 0xd7ab:case 0xd7c9:
        s->pc+=0x1e;break;
      case 0xd7e7:s->pc=0xd809;break;
      case 0xd809:s->pc=0xd831;break;
      case 0xd831:s->pc=0xd84c;break;
      case 0xd84c:s->pc=0xd871;break;
      case 0xd871:s->pc=0xd6b7;break;
      default:return 0x40000u+s->pc;
    }
  return 0;
}

/* $F25A: NPC tables use their own bank; transition words stay at $47A56. */
static int encounter_pose(uint8_t *o,const uint8_t *rom,unsigned event,int timed)
{
  const uint8_t *b=rom+0x10000u*o[17];
  unsigned base=pl_le(o+15),key=b[pl_le(o+48)+event];
  unsigned slot=key<b[base]?b[base+key]:255;
  const uint8_t *row=b+((base+b[base+1]+8*o[20])&65535);
  const uint8_t *table=rom+0x47a56+pl_be(row+4);
  unsigned t=slot==255?65535:pl_be(table+2*slot);
  if(t==65535)
    {
      slot=b[base+b[pl_le(o+48)+2]];
      if(slot==255)return -1;
      t=pl_be(table+2*slot);
    }
  if(t==65535)return -1;
  unsigned dest=pl_be(b+base+((b[base]+2*(t>>8)-2)&255));
  row=b+((dest+b[dest+1]+8*(t&255))&65535);
  if(timed){o[18]+=2;if(o[18]<row[2])return 0;}
  script_word(o+1,pl_be(row));script_word(o+15,dest);
  o[35]=row[7];o[20]=(uint8_t)t;o[18]=0;
  if(!(o[29]&128))o[21]=(row[3]&63)+1;
  return 0;
}

/* $113EE computes distances before player movement. */
static void encounter_range(uint8_t *o,const uint8_t *p)
{
  int x=(int)pl_le(o+6)-pl_le(p+6),y=(int)pl_le(o+9)-pl_le(p+9);
  unsigned f=o[28]&32,dir=o[35]&15;
  if(o[3]!=p[3])f|=2;
  if(x<0){x=-x;f|=16;}
  if(y<0){y=-y;f|=128;}
  if(y>=48)f|=4;
  if(dir==4 || dir==5)f|=64;
  if(dir>=2)f=(f&~32u)|((dir&1)<<5);
  if((f^(f>>1))&16)f|=8;
  o[28]=f;script_word(o+31,x);script_word(o+33,y);
}

static unsigned encounter_script(struct npc20_slot *n,struct attack_batch *b,
                                 const uint8_t *p,struct game_rng *rng)
{
  uint8_t *o=n->obj;
  unsigned pc=pl_le(o+38),tile=n->terrain;
  switch(pc)
    {
      case 0xecb8:
        o[30]|=64;o[3]=p[3];o[4]=p[4];
        script_word(o+6,pl_le(p+6));script_word(o+9,pl_le(p+9));
        return npc20_yield(n,0xecc9,2);
      case 0xecc9:
        o[25]=2;script_word(o+46,0x3848);o[22]=0;
      choose_side: /* $39659: scale a 16-bit draw to [1,2]. */
        if(game_random(rng,1)&0x8000)return npc20_yield(n,0x9695,3);
        return npc20_yield(n,0x9666,4);
      case 0x9695:
        if((o[30]&8) || n->contact)return 0x398c1;
        return npc20_yield(n,0x96a0,3);
      case 0x96a0:
        if(tile==2 || tile==3 || tile==5 || tile==6 || tile==8 || tile==9 ||
           tile==0x18 || tile==0x1c || tile==0x30 || tile==0x31 || tile==0x32 ||
           tile==0x16 || tile==0x17)return 0x398c1;
        if(o[30]&1)return npc20_yield(n,0x9695,3);
        if(n->contact || (o[28]&1))return 0x398c1;
        script_word(o+46,0x3846);
        if(o[51]!=0xcc)return 0x3eccc;
        goto reveal;
      case 0x9666:
        if((o[30]&8) || n->contact)return 0x398c1;
        return npc20_yield(n,0x9671,4);
      case 0x9671:
        if(tile==0x31 && o[51]==0xcc){o[51]=0;o[9]=239;goto choose_side;}
        else if(tile==2 || tile==3 || tile==5 || tile==6 || tile==8 || tile==9 ||
                tile==0x18 || tile==0x1c || tile==0x30 || tile==0x31 || tile==0x32 ||
                tile==0x16 || tile==0x17)return 0x398c1;
        else if(!(o[30]&1))
          {
            if(n->contact || (o[28]&1))return 0x398c1;
            if(o[51] || tile==11)return 0x3ece2;
            script_word(o+46,0x3846);
            return npc20_yield(n,0xecea,2);
          }
        return npc20_yield(n,0x9666,4);
      case 0xecea:
        if(tile==8 || tile==9)return 0x3ed12;
        if(tile==11 || o[51]==255)return 0x3f3ad;
      reveal:
        o[51]=0xcc;o[29]|=2;o[30]&=~64;
        return npc20_yield(n,0xed38,(o[28]&16)?4:3);
      case 0xed38:
        if(tile==19)return 0x3ede7;
        {
          unsigned ret=npc20_contact(o,n->player_x,p[9],n->flag70,n->stage,n->value);
          if(ret!=0x394af)return ret;
        }
        if(o[30]&8)return 0x388e5;
        if(o[28]&1)return 0x3f3ad;
        if(o[pl_le(o+6)<pl_le(p+6)?36:37]>27)
          {
            if(n->contact)return 0x3ee08;
            if(pl_le(o+31)>70)return npc20_yield(n,0xed38,(o[28]&16)?4:3);
          }
        if((o[28]&8) && !n->flag4e && (o[28]&64))return 0x39482;
        return npc20_yield(n,0xed5d,2);
      default:return npc20_step(n,b,p[9]);
    }
}

/* $3F1B6 / $3F1FD cancel the interrupted call ($4E), then call
 * $3F250 or $3F2B8. Only the opening enemy's stack is owned here. */
static unsigned encounter_impact(struct npc20_slot *n,unsigned entry,const uint8_t *rom)
{
  uint8_t *o=n->obj;
  if(o[25]!=2 || o[50]!=1 || !o[9])return entry;
  int heavy=entry==0x3f1fd;
  n->caller=heavy?0xf20e:0xf1c7;
  script_word(o+46,0x3848);
  o[30]|=8;o[9]--;
  n->event=12; /* $CC selects the impact pose before the first four $43 steps. */
  for(unsigned i=0;i<8;i++)
    {
      if(i==4)n->event=(o[28]&16)?4:3;
      if(encounter_pose(o,rom,n->event,0)<0)return 0xf3d6;
    }
  return npc20_yield(n,heavy?0xf2c6:0xf25e,n->event);
}

static unsigned encounter_hold(struct npc20_slot *n,unsigned resume,unsigned event,
                               unsigned limit,unsigned end)
{
  uint8_t *o=n->obj;
  if(pl_le(o+38)!=resume)o[42]=o[43]=0;
  if(o[42]<limit)o[42]++;
  else resume=end;
  return npc20_yield(n,resume,event);
}

/* $388E5: clear X velocity before entering the downed pose. */
static unsigned encounter_down(struct npc20_slot *n)
{
  script_word(n->obj+11,0);
  return encounter_hold(n,0x8d9e,2,30,0x8da1);
}

static unsigned encounter_react(struct npc20_slot *n,const uint8_t *rom)
{
  uint8_t *o=n->obj;
  unsigned pc=pl_le(o+38);
  if(n->terrain==8 || n->terrain==9)return 0x3f0b6;
  switch(pc)
    {
      case 0xf25e:case 0xf2c6:
        script_word(o+13,0xfe00);
        script_word(o+11,n->player_x>pl_le(o+6)?0xfd00:0x0300);
        if(pc==0xf25e)
          {
            for(unsigned i=0;i<2;i++)if(encounter_pose(o,rom,9,0)<0)return 0xf3d6;
            return npc20_yield(n,0xf274,9);
          }
        o[29]|=128;
        /* fall through */
      case 0xf274:case 0xf278:case 0xf2df:
        {
          int heavy=pc==0xf2c6 || pc==0xf2df;
          if(pc==0xf274 || pc==0xf2c6){o[21]=5;o[42]=o[43]=0;}
          n->flag70=1;n->stage=o[4];
          /* $03 holds the saved address while above the ground. */
          unsigned next=heavy?0xf2df:0xf278;
          if(!n->contact)next=heavy?0xf2fb:0xf293;
          return npc20_yield(n,next,heavy?8:255);
        }
      case 0xf293:
        n->flag70=0;n->stage=255;
        /* fall through */
      case 0xf2a0:return encounter_hold(n,0xf2a0,7,3,0xf2ab);
      case 0xf2ab:case 0xf2ac:return encounter_hold(n,0xf2ac,6,10,0xf2b7);
      case 0xf2b7:case 0xf2fb:
        {
          int heavy=pc==0xf2fb;
          if(n->caller!=(heavy?0xf20e:0xf1c7) || pl_le(o+46)!=0x3848)return 0x30000+pc;
          if(heavy){o[29]&=127;n->flag70=0;n->stage=255;}
          n->caller=0;script_word(o+46,0x3846);
          o[30]&=~8u;o[40]+=heavy?2:1;
          if(o[40]>=3 && !heavy)return encounter_down(n);
          if(heavy && o[40]>=3)return encounter_hold(n,0xf219,6,10,0xf224);
          if(heavy)return encounter_hold(n,0xf228,5,10,0xf233);
          return encounter_hold(n,0xf1d5,5,10,0xf1e0);
        }
      case 0xf219:return encounter_hold(n,0xf219,6,10,0xf224);
      case 0xf224:return encounter_down(n);
      case 0xf1d5:return encounter_hold(n,pc,5,10,0xf1e0);
      case 0xf228:return encounter_hold(n,pc,5,10,0xf233);
      case 0xf1e0:case 0xf233:
        o[30]=0;
        if(o[28]&1)return 0x3f3ad;
        if(o[50]!=1)return 0x30000+pc;
        return npc20_yield(n,0xed5d,2);
      default:return 0x30000+pc;
    }
}

/* Handlers 5 and 8 use the velocities set by the script. Only 5 applies
 * gravity. The landing test includes carry from the fractional byte. */
static unsigned encounter_motion(uint8_t *o,unsigned layer)
{
  unsigned h=o[21];
  if(h==16){o[30]|=8;return 0;}
  if(h==5)
    {
      unsigned vy=pl_le(o+13),rem=(o[9]+1)&7;
      int rising=vy>=0x8000;
      if(rising || vy<0x1000)vy=(vy+0x8c)&65535;
      if(!rising && vy && ((rem+((o[8]+vy)>>8))>>3)>=layer)
        {
          vy=layer?(8*layer-rem)*256:0;
          o[8]=0;
        }
      script_word(o+13,vy);
    }
  else if(h!=8)
    {
      if(h>4 || h==2)return 0xf880;
      script_word(o+11,h==3?0xfd00:h==4?0x0300:0);script_word(o+13,0);
    }
  int x=(int)pl_le(o+6)+(int8_t)o[12];
  if(x<0 || x>=1536)return 0xfdfa;
  if(o[3]!=(x>>8))o[30]|=128;
  script_word(o+6,x);o[3]=o[7];
  script_word(o+8,pl_le(o+8)+pl_le(o+13));
  return 0;
}

static unsigned encounter_tick(struct npc20_slot *n,struct attack_batch *b,
                               const uint8_t *p,const uint8_t *rom,unsigned cx,unsigned cy,
                               struct game_rng *rng)
{
  uint8_t *o=n->obj;
  n->player_x=pl_le(p+6);
  if(p[4]!=o[4])return 0x11416;
  {
      struct player sample={0};struct move_context c;
      if(o[9])
        {
          memcpy(sample.obj,o,sizeof sample.obj);sample.obj[0]=1;
          if(!terrain_query(&sample,&c))return 0xebc6;
          n->terrain=sample.terrain;n->contact=c.layer;
        }
      unsigned pc=pl_le(o+38);
      unsigned stop;
      /* $388E5 -> $38D9D, opening slot. $82 yields once more at limit.
       * $38DA1 hides the actor; $38DC5 releases it without a pose step. */
      if(pc==0x8d9e)stop=encounter_hold(n,pc,2,30,0x8da1);
      else if(pc==0x8da1 || pc==0x8db3)
        {
          o[30]|=64;
          stop=encounter_hold(n,0x8db3,2,70,0x8db6);
        }
      else if(pc==0x8db6){o[0]=0;n->event=0;stop=0;}
      else stop=pc>=0xf1d5 && pc<=0xf2fb?encounter_react(n,rom):encounter_script(n,b,p,rng);
      if(stop==0x3f1b6 || stop==0x3f1fd)stop=encounter_impact(n,stop,rom);
      if(stop)return stop;
      /* $39487 -> $38F19: three untimed $43 transitions precede $C2. */
      if(pl_le(o+38)==0xed5d && (o[28]&8) && !n->flag4e)
        for(unsigned j=0;j<3;j++)
          if(encounter_pose(o,rom,(o[28]&16)?4:3,0)<0)return 0xf3d6;
      if(o[0] && n->event!=255 && encounter_pose(o,rom,n->event,1)<0)return 0xf25a;
      if(pc!=0xecb8)
        game_surface(rng,o+62,rom,0,pl_le(o+6),o[9],pl_le(o+13),o[21],
                     n->terrain,n->contact,pl_le(p+38),!o[0]);
      if(!o[0])return 0;
      o[30]=(o[30]&~1u)|(pl_le(o+6)-cx<255 && pl_le(o+9)-cy<303);
      return encounter_motion(o,n->contact);
    }
}
#endif
