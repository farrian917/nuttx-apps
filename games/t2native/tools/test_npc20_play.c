#include <assert.h>
#include <stdio.h>
#include <play.h>
static struct play_state g;
static uint8_t rom[1048576];
int main(int argc,char **argv)
{
  assert(argc==2);
  FILE *f=fopen(argv[1],"rb");
  assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
  assert(play_init(&g,rom));
  struct npc20_slot *n=&g.enemy;
  uint8_t *o=n->obj;
  o[0]=0x20;script_word(o+38,0xee9a);script_word(o+46,0x3848);
  assert(npc20_step(n,&g.attacks,239)==0x3ee9a && pl_le(o+46)==0x3848);
  n->caller=0xed6f;
  assert(!play_step(&g));
  assert(pl_le(o+38)==0xed71 && pl_le(o+46)==0x3846 && n->event==2);
  script_word(o+31,29);o[9]=g.player.obj[9];
  assert(!play_step(&g) && pl_le(o+38)==0xed5d);
  assert(!play_step(&g) && pl_le(o+38)==0xed82);
  assert(!play_step(&g) && pl_le(o+38)==0xeea2 && n->caller==0xeda0);
  assert(pl_le(o+46)==0x3848 && n->event==11 && o[42]==1);
  assert(play_reset(&g));o[0]=0x20;
  script_word(o+38,0xed71);script_word(o+31,95);
  assert(!play_step(&g) && pl_le(o+38)==0xed5d);
  for(unsigned i=0;i<17;i++)assert(!play_step(&g));
  assert(n->caller==0xed6f && pl_le(o+38)==0xee59);
  o[3]=3;script_word(o+6,893);o[9]=239;
  assert(!play_step(&g) && pl_le(o+38)==0xee83);
  assert(n->shot.pc==0xeed7 && n->shot.x==880 && n->shot.y==211);
  assert(!play_step(&g) && n->shot.pc==0xeef8 && n->shot.x==880);
  assert(!play_step(&g) && n->shot.x==875);
  assert(play_reset(&g) && !n->shot.pc);
  g.player.obj[3]=3;script_word(g.player.obj+6,827);g.player.obj[9]=239;
  o[0]=0x20;o[3]=3;script_word(o+6,893);o[9]=239;script_word(o+38,0xee59);
  for(unsigned k=0;k<12;k++)
    {
      assert(!play_step(&g));
      assert(g.player.obj[27]==(k==11?198:200));
    }
  assert(!n->shot.pc && g.script.pending71 && !g.attacks.count);
  assert(!play_step(&g) && g.script.active71);
  assert(play_reset(&g));
  o[3]=3;script_word(o+6,857);o[9]=239;o[28]=32;
  assert(!shot25_spawn(&n->shot,o) && n->shot.x==876);
  assert(shot25_spawn(&n->shot,o)==0x3ee59);
  struct player moving=g.player;
  moving.obj[3]=3;moving.obj[9]=239;
  for(unsigned k=0;k<=20;k++)
    {
      unsigned old=941+2*k;
      script_word(moving.obj+6,old+2);
      assert(!shot25_step(&n->shot,&g.attacks,old,&moving,0));
      assert(n->shot.x==876+5*k);
      assert(!!n->shot.pc==(k<20));
      world_attacks(&g.attacks,&moving,&g.script,0);
    }
  assert(n->shot.distance==5 && moving.obj[27]==198 && n->shot.attr==32);
  assert(play_reset(&g));
  puts("PASS ranged shot from NPC phase through player reaction");
  assert(play_reset(&g));o[0]=0x20;
  script_word(o+38,0xed71);script_word(o+31,96);
  assert(!play_step(&g) && pl_le(o+38)==0xed38 && n->event==3);
  script_word(o+38,0xeda2);script_word(o+31,19);
  assert(!play_step(&g) && pl_le(o+38)==0xeda8);
  assert(!play_step(&g) && pl_le(o+38)==0xed82);
  assert(!play_step(&g) && pl_le(o+38)==0xedc3);
  o[28]=8;script_word(o+38,0xed82);script_word(o+31,20);
  for(unsigned i=0;i<4;i++)assert(!play_step(&g));
  assert(pl_le(o+38)==0xed98 && o[42]==3);
  o[9]=g.player.obj[9];
  assert(!play_step(&g) && pl_le(o+38)==0xeea2);
  puts("PASS NPC caller distances, turn delay and attack selection");
  for(unsigned k=0;k<3;k++)
    {
      assert(play_reset(&g) && !o[0]);
      o[0]=0x20;o[9]=g.player.obj[9];o[28]=k==2?8:0;
      script_word(o+38,0xee9b);script_word(o+46,0x3848);n->caller=0xeda0;
      for(unsigned i=0;i<10;i++)
        {
          script_word(o+31,i==9 && k==1?26:25);
          assert(!play_step(&g));
          assert(n->event==(i<4?11:23) && g.player.obj[27]==200);
        }
      assert(pl_le(o+38)==0xeeb1);
      assert(!play_step(&g) && n->event==12 && o[42]==1);
      assert(g.player.obj[27]==(k?200:198) && g.script.pending71==!k);
      assert(!g.attacks.count);
      for(unsigned i=0;i<60;i++)assert(!play_step(&g));
      assert(pl_le(o+38)==0xeec5 && !play_step(&g));
      assert(pl_le(o+38)==0xeda2 && pl_le(o+46)==0x3846);
      assert(g.player.obj[27]==(k?200:198));
    }
  puts("PASS NPC returns, melee hit/miss, recovery and restart");
}
