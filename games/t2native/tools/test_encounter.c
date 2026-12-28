#include <assert.h>
#include <stdio.h>
#include <play.h>
static struct play_state g;
static uint8_t rom[1048576],view[320*224];
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
 /* Both outcomes must be possible on the first spawn, independent of
  * the number of times this slot has been scheduled. */
 for(unsigned left=0;left<2;left++){
   assert(play_init(&g,rom));
   for(int i=0;i<6;i++)assert(!play_step(&g));
   if(left)g.rng=(struct game_rng){0x936c,0xab6d,0x9dd8};
   unsigned stop=play_step(&g);
   assert(!stop && pl_le(g.enemy.obj+38)==(left?0x9695:0x9666));
 }
 struct npc20_slot dummy={0};
 struct opening_script gate={.pc=0xd733,.limit=1,.count=1};
 assert(!opening_tick(&gate,&dummy,rom) && !dummy.obj[0]);
 gate=(struct opening_script){.pc=0xd733,.limit=1,.flags=2};
 assert(!opening_tick(&gate,&dummy,rom) && !dummy.obj[0]);
 assert(play_init(&g,rom));assert(!play_key(&g,'n'));
 for(unsigned i=0;i<5;i++){assert(!g.enemy.obj[0]);assert(!play_step(&g));}
 uint8_t *o=g.enemy.obj;
 assert(!o[0] && g.opening.pc==0xd733);
 assert(!play_step(&g) && o[0]==32 && g.opening.flags==2 && g.opening.count==1 && pl_le(o+6)==767 && (o[30]&64));
 assert(!play_key(&g,'n') && pl_le(o+38)==0xecc9);
 unsigned visible=0,shots=0,hits=0,seen=0,bullets=0;
 static uint8_t other[320*224];
 for(int i=1;i<=280;i++){
   if(i==10)play_key(&g,'d');
   if(pl_le(g.player.obj+6)>=827)play_key(&g,'s');
   unsigned stop=play_step(&g);
   if(stop){fprintf(stderr,"stop %x i%d pc%x x%u y%u\n",stop,i,pl_le(o+38),pl_le(o+6),o[9]);return 1;}
   assert(play_draw(&g,view));
   if(i==5)assert(pl_le(o+6)==770 && pl_le(o+1)==4072);
   if(!(o[30]&64) && pl_le(o+6)<g.camera.x+240)visible++;
   if(g.enemy.shot.pc==0xeef8){
     g.enemy.shot.pc=0;assert(play_draw(&g,other));g.enemy.shot.pc=0xeef8;
     bullets+=memcmp(view,other,sizeof view)!=0;
   }
   if(!(o[30]&64)){
     o[30]|=64;assert(play_draw(&g,other));o[30]&=~64;
     seen+=memcmp(view,other,sizeof view)!=0;
   }
   shots+=g.enemy.shot.pc==0xeed7;hits+=g.script.pending71;
 }
 printf("encounter: visible=%u shots=%u hits=%u hp=%u x=%u\n",visible,shots,hits,g.player.obj[27],pl_le(o+6));
 fprintf(stderr,"enemy visible %u shot visible %u hits %u\n",seen,bullets,hits);
 assert(seen && bullets);
 assert(visible && shots==4 && hits==4 && g.player.obj[27]==192);
 assert(!play_key(&g,'r') && !o[0] && !g.enemy.shot.pc);
 /* The starting ledge protects the stationary player (page 2, x=$FF). */
 shots=0;
 for(int i=0;i<281;i++){
   assert(!play_step(&g));shots+=g.enemy.shot.pc==0xeed7;
 }
 assert(shots>1 && g.player.obj[27]==200);
 o[50]=1;script_word(o+6,893);script_word(o+31,8);
 assert(npc20_contact(o,885,239,0,0,0x16)==0x3f1b6);
 assert(npc20_contact(o,885,239,0,0,0x18)==0x3f1fd);
 assert(0x394af==npc20_contact(o,885,239,0,0,0x15));
 assert(0x394af==npc20_contact(o,885,239,0,0,0x17));
 assert(npc20_contact(o,901,239,0,0,0x15)==0x3f1b6);
 assert(npc20_contact(o,901,239,0,0,0x17)==0x3f1fd);
 script_word(o+31,6);assert(0x394af==npc20_contact(o,885,239,0,0,0x16));
 script_word(o+31,24);assert(0x394af==npc20_contact(o,885,239,0,0,0x16));
 for(unsigned a=0;a<2;a++){
   assert(play_reset(&g));
   unsigned stop=0;
   int airborne=0,resumed=0;
   for(int tick=0;tick<211 && !stop;tick++){
     if(tick==15)play_key(&g,'d');
     if(tick==159)play_key(&g,'s');
     if(tick==166)play_key(&g,a?'z':'x');
     stop=play_step(&g);
     if(stop)fprintf(stderr,"attack %u tick %d stop %x pc%x y%u h%u\n",a,tick,stop,pl_le(o+38),o[9],o[21]);
     if(tick>=166){
       assert(play_draw(&g,view));
       if(o[21]==5 && o[9]<238)airborne++;
       if(airborne && pl_le(o+38)==0xed5d && !(o[30]&8))resumed++;
     }
   }
   assert(!stop && airborne && resumed && o[40]==a+1 && o[27]==3);
 }
 /* Chain actual hit counters; isolate combat from the area transition
  * by placing the player in range again for the second strike. */
 assert(play_reset(&g));
 for(int tick=0;tick<=326;tick++){
   if(tick==15)play_key(&g,'d');
   if(tick==159)play_key(&g,'s');
   if(tick==166)play_key(&g,'x');
   if(tick==199){
     assert(o[40]==1);
     script_word(g.player.obj+6,pl_le(o+6)-21);
     g.player.obj[3]=g.player.obj[7];
     play_key(&g,'z');
   }
   unsigned stop=play_step(&g);
   assert(!stop);
   if(tick>=199 && tick<326)assert(o[0]==32);
 }
 assert(!o[0] && o[40]==3 && !g.encounter);
 /* Seed prior points, then deliver the threshold-crossing hit via input. */
 for(unsigned a=0;a<2;a++){
   assert(play_reset(&g));
   unsigned down=0,hidden=0;
   for(int tick=0;tick<340;tick++){
     if(tick==15)play_key(&g,'d');
     if(tick==159)play_key(&g,'s');
     if(tick==166){o[40]=2;play_key(&g,a?'z':'x');}
     unsigned stop=play_step(&g);
     if(stop){fprintf(stderr,"defeat stop %x tick %d\n",stop,tick);return 1;}
     if(tick<166)continue;
     if(!o[0])break;
     unsigned pc=pl_le(o+38);
     if(pc==0x8d9e || pc==0x8da1){assert(!(o[30]&64));down++;}
     if(pc==0x8db3 || pc==0x8db6){assert(o[30]&64);hidden++;}
     if(down)assert(!pl_le(o+11) && o[40]==3+a && o[27]==3 && o[21]==16);
     assert(play_draw(&g,view));
   }
   assert(down==31 && hidden==71 && !o[0] && !g.encounter);
   assert(!g.opening.count && !(g.opening.flags&2));
   unsigned wait=0,approach=0,revealed=0;
   while(!g.encounter && wait<14){
     unsigned due=g.opening.pc==0xd733;
     unsigned stop=play_step(&g);wait++;
     assert(!stop && !!g.encounter==due);
   }
   assert(g.encounter && !o[40] && pl_le(o+38)==0xecc9);
   assert(g.opening.count==1 && g.opening.flags==2);
   for(int i=0;i<80;i++){
     unsigned stop=play_step(&g),pc=pl_le(o+38);
     if(stop){fprintf(stderr,"respawn stop %x at %d x%u\n",stop,i,pl_le(o+6));return 1;}
     if(!i && !a)assert(g.rng.a==0x94ef && g.rng.b==0xab6d && g.rng.c==0xf1de);
     if(pc==0x9695 || pc==0x96a0){assert(o[30]&64);approach++;}
     if(pc==0xed38 && !(o[30]&64)){revealed=1;break;}
   }
   assert(wait==(a?9:5) && approach==46 && revealed && play_draw(&g,view));
   unsigned fired=0;
   for(int i=0;i<110;i++){
     unsigned stop=play_step(&g);
     if(stop){fprintf(stderr,"second attack stop %x at %d\n",stop,i);return 1;}
     if(g.enemy.shot.pc==0xeed7)fired++;
   }
   assert(fired>=2 && g.opening.count==1 && g.encounter);
   printf("respawn: wait %u approach %u\n",wait,approach);
 }
 puts("PASS X/Z defeat holds, slot release and clean reuse");
 puts("PASS player Z/X knockback, landing and return to pursuit");
 puts("PASS idle cover, projectile retirement and repeated fire");
}