/* Host only. Pass the original 1 MiB ROM; never linked into NuttX. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "m68k.h"
#include "behavior_check.h"
#include "move_check.h"
#include "terrain.h"
#include "world.h"
#include <play.h>
#include <string.h>
static uint8_t rom[1048576], ram[65536];
unsigned m68k_read_memory_8(unsigned a){a&=0xffffff;assert(a<sizeof rom||a>=0xff0000);return a<sizeof rom?rom[a]:ram[a&65535];}
unsigned m68k_read_memory_16(unsigned a){return m68k_read_memory_8(a)*256u+m68k_read_memory_8(a+1);}
unsigned m68k_read_memory_32(unsigned a){return m68k_read_memory_16(a)*65536u+m68k_read_memory_16(a+2);}
void m68k_write_memory_8(unsigned a,unsigned v){assert((a&0xffffff)>=0xff0000);ram[a&65535]=v;}
void m68k_write_memory_16(unsigned a,unsigned v){m68k_write_memory_8(a,v>>8);m68k_write_memory_8(a+1,v);}
void m68k_write_memory_32(unsigned a,unsigned v){m68k_write_memory_16(a,v>>16);m68k_write_memory_16(a+2,v);}
static int boundary;
static void block(unsigned pc,unsigned end,unsigned alt)
{
  m68k_set_reg(M68K_REG_PC,pc);
  for(int i=0;i<((pc==0xdf5e || pc==0x6f10)?2500000:pc==0xf1e0?12000:1500);i++) {
    m68k_execute(1);
    unsigned at=m68k_get_reg(NULL,M68K_REG_PC);
    /* Stop before indexing page $ff outside the level map. */
    if(at==0x8148 && pc==0xebc6){boundary=1;return;}
    if(at==end || (alt && at==alt))return;
  }
  fprintf(stderr,"unexpected exit from %x at %x\n",pc,m68k_get_reg(NULL,M68K_REG_PC));abort();
}
static uint8_t *o=ram+0x3000;
static unsigned le(int i){return o[i]+256u*o[i+1];}
static void setle(int i,unsigned v){o[i]=v;o[i+1]=v>>8;}
static uint32_t sig=2166136261u;
static void record(uint32_t value){sig=(sig^value)*16777619u;}
static void call_rom(unsigned pc)
{
  m68k_set_reg(M68K_REG_SP,0xffef00);
  m68k_write_memory_32(0xffef00,0x200);
  m68k_set_reg(M68K_REG_A5,0xff3000);
  m68k_set_reg(M68K_REG_D5,0);
  block(pc,0x200,0);
}
int main(int argc,char **argv)
{
  assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
  assert(fread(rom,1,sizeof rom,f)==sizeof rom && fgetc(f)==EOF);fclose(f);
  m68k_init();m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();
  m68k_set_reg(M68K_REG_A5,0xff3000);
  block(0xea10,0xea28,0);
  for(unsigned p=0;p<256;p++) {
    ram[6]=p;block(0x616a,0x61be,0);
    uint16_t pad=t2_pad(p);assert(pad==m68k_read_memory_16(0xff269a));
    record(m68k_read_memory_16(0xff269a));
    for(unsigned a=0;a<256;a++)for(unsigned k=0;k<4;k++) {
      o[0x23]=k;ram[0x272a]=a;ram[0x27af]=(a^p)&1;setle(11,0xfe42);
      uint8_t latch=ram[0x27af];uint16_t vx=le(11);
      block(0xf532,0xf604,0);
      assert(t2_action(pad,k,a,&latch,&vx)==ram[0x26a0]);
      record(ram[0x26a0]);record(ram[0x27af]);record(le(11));
      assert(latch==ram[0x27af] && vx==le(11));
    }
  }
  puts("PASS 256 pad states and 262144 action cases");
  for(unsigned i=0;i<65536;i++) {
    uint16_t vx=i*173u,vy=i,x=i*331u,y=i*29u;
    unsigned dir=(i>>6)&3;ram[0x269b]=dir;o[0]=1;
    setle(11,vx);setle(13,vy);setle(5,x);setle(8,y);
    block(0x10962,0x109d8,0xfa4c);
    t2_air(dir,&vx,&vy);assert(vx==le(11)&&vy==le(13));
    block(0xfc9e,0xfcca,0);
    record(le(11));record(le(13));record(le(5));record(le(8));
    t2_integrate(&x,&y,vx,vy);assert(x==le(5)&&y==le(8));
  }
  printf("ROM signature: %08x\n",sig);
  puts("PASS 65536 vertical speeds and position updates");
  /* Exercise consecutive calls without copying the reference object back.
   * Hold world flags fixed; stop at the script boundary on zero durations. */
  sig=2166136261u;
  static struct actor_cache ac;
  unsigned changes=0,previous=0;
  struct player p=player_seed();
  memcpy(o,p.obj,sizeof p.obj);
  ram[0x272a]=1;ram[0x27af]=0;ram[0x260]=ram[0x261]=ram[0x26a1]=0;
  for(unsigned n=0;n<512;n++) {
    ram[6]=player_input(n);block(0x616a,0x61be,0);
    m68k_set_reg(M68K_REG_SP,0xffef00);
    m68k_write_memory_32(0xffef00,0x200);
    block(0xf528,0x200,0);
    m68k_set_reg(M68K_REG_SP,0xffef00);
    block(0xf25a,0x200,0xf1e0);
    ram[0x26a1]=ram[0x269e];
    int r=player_tick(&p,rom+0x30000,t2_pad(ram[6]));
    if(r<0 || memcmp(o,p.obj,sizeof p.obj) || p.event!=ram[0x26b9] || p.cmd!=ram[0x269e] || p.latch!=ram[0x27af]) {
      fprintf(stderr,"diverged at step %u event %x/%x\n",n,p.event,ram[0x26b9]);abort();
    }
    int pieces=actor_frame(&ac,rom,sizeof rom,&p,0,639,31);
    assert(pieces>0);
    if(previous!=pl_le(o+1))changes++;
    previous=pl_le(o+1);
    record(ram[0x26b9]);record(ram[0x269e]);record(ram[0x27af]);
    for(unsigned j=0;j<sizeof p.obj;j++)record(o[j]);
  }
  printf("PASS native frame changes=%u cache misses=%u\n",changes,ac.loads);
  assert(changes>10 && ac.loads<512);
  printf("PASS 512 chained player updates signature %08x\n",sig);
  /* Run the real $F880 entry for each slot through its first external
   * dependency, not just a comparison with a copy of the offset table. */
  sig=2166136261u;
  for(unsigned h=0;h<=72;h++)for(unsigned n=0;n<256;n++) {
    struct behavior_env e;
    behavior_vector(&p,&e,h,n);
    memcpy(o,p.obj,sizeof p.obj);
    setle(0x3a,e.jump_y);
    ram[0x28cf]=e.request;ram[0x26ba]=e.ba;ram[0x26bb]=e.bb;
    ram[0x27af]=p.latch;ram[0x272a]=p.terrain;ram[0x2767]=e.stage;
    ram[0x269b]=e.directions;
    m68k_set_reg(M68K_REG_SP,0xffef00);
    m68k_write_memory_32(0xffef00,0x200);
    m68k_set_reg(M68K_REG_PC,0xf880);
    unsigned target=0,stop=0;
    for(int step=0;step<140;step++) {
      unsigned pc=m68k_get_reg(NULL,M68K_REG_PC);
      m68k_execute(1);
      unsigned at=m68k_get_reg(NULL,M68K_REG_PC);
      if(pc==0xf8b4 || pc==0xf8c4)target=at;
      if(at==0x200 || at==0xfa4c || at==0x109d8 || at==0x103f6 ||
         at==0xebc6 || at==0x128c4 || at==0x10f26){stop=at;break;}
    }
    assert(stop && target);
    unsigned actual=player_dispatch(&p,&e);
    if(target!=behavior_target(h) || actual!=(stop==0x200?0:stop) ||
       memcmp(p.obj,o,sizeof p.obj) || p.latch!=ram[0x27af] ||
       e.jump_y!=le(0x3a) || e.request!=ram[0x28cf] ||
       e.ba!=ram[0x26ba] || e.bb!=ram[0x26bb]) {
      fprintf(stderr,"handler %u case %u entry %x next %x/%x\n",h,n,target,actual,stop);
      for(int j=0;j<56;j++)if(p.obj[j]!=o[j])fprintf(stderr," +%x got %x want %x\n",j,p.obj[j],o[j]);
      abort();
    }
    record(target);record(stop==0x200?0:stop);
    for(unsigned j=0;j<sizeof p.obj;j++)record(o[j]);
    record(ram[0x27af]);record(le(0x3a));record(ram[0x28cf]);record(ram[0x26ba]);record(ram[0x26bb]);
  }
  printf("PASS dispatch 0..72 x 256 signature %08x\n",sig);
  struct behavior_env env={0};
  p=player_seed();p.obj[0]=0;assert(player_dispatch(&p,&env)==0);
  p.obj[0]=2;assert(player_dispatch(&p,&env)==BEHAVIOR_INVALID);
  p.obj[0]=1;p.obj[21]=73;assert(player_dispatch(&p,&env)==BEHAVIOR_INVALID);
  /* $FA4C: compare all object bytes and the special tile exit. */
  sig=2166136261u;
  m68k_write_memory_32(0xff26aa,0x17879);
  for(unsigned i=0;i<MOVE_CASES;i++) {
    struct move_context c=move_case(&p,i);
    memcpy(o,p.obj,sizeof p.obj);
    ram[0x2728]=c.surface;ram[0x2729]=c.layer;
    ram[0x272a]=p.terrain;ram[0x272b]=c.link;
    m68k_set_reg(M68K_REG_SP,0xffef00);
    m68k_write_memory_32(0xffef00,0x200);
    block(0xfa4c,0x200,0x10776);
    unsigned exit_pc=m68k_get_reg(NULL,M68K_REG_PC)==0x200 ? 0 : 0x10776;
    unsigned next=player_move(&p,&c);
    if(next!=exit_pc || memcmp(p.obj,o,sizeof p.obj)) {
      fprintf(stderr,"movement %u next %x/%x\n",i,next,exit_pc);
      for(int j=0;j<56;j++)if(p.obj[j]!=o[j])fprintf(stderr," +%x got %x want %x\n",j,p.obj[j],o[j]);
      abort();
    }
    if(next)assert((m68k_get_reg(NULL,M68K_REG_D0)&255)==c.link);
    record(exit_pc);
    for(unsigned j=0;j<sizeof p.obj;j++)record(o[j]);
  }
  printf("PASS movement %u signature %08x\n",MOVE_CASES,sig);
  /* Consecutive movement on the observed starting surface, not a level
   * simulation. Do not copy positions back from the reference CPU. */
  p=player_seed();
  memcpy(o,p.obj,sizeof p.obj);
  ram[0x2728]=ram[0x272a]=1;ram[0x2729]=ram[0x272b]=0;
  struct move_context flat={1,0,0};
  for(unsigned n=0;n<600;n++) {
    uint16_t vx=n<300 ? 0x0200 : 0xfe00;
    behavior_velocity(p.obj,vx,0);setle(11,vx);setle(13,0);
    m68k_set_reg(M68K_REG_SP,0xffef00);
    m68k_write_memory_32(0xffef00,0x200);
    block(0xfa4c,0x200,0x10776);
    assert(player_move(&p,&flat)==0 && !memcmp(o,p.obj,sizeof p.obj));
  }
  assert(o[3]==2 && le(5)==0xff00);
  puts("PASS 600 continuous horizontal updates across page boundaries");
  m68k_set_reg(M68K_REG_SP,0xffef00);
  m68k_write_memory_32(0xffef00,0x200);
  m68k_set_reg(M68K_REG_A0,0x8c66c);
  m68k_set_reg(M68K_REG_A1,0xff0690);
  block(0xdf5e,0x200,0);
  assert(!memcmp(level_columns,ram+0x690,sizeof level_columns));
  m68k_write_memory_32(0xff26aa,0x17879);
  unsigned hits=0, edges=0;
  sig=2166136261u;
  for(unsigned i=0;i<TERRAIN_CASES;i++) {
    p=terrain_case(i);
    memcpy(o,p.obj,sizeof p.obj);
    m68k_set_reg(M68K_REG_A5,0xff3000);
    m68k_set_reg(M68K_REG_SP,0xffef00);
    m68k_write_memory_32(0xffef00,0x200);
    boundary=0;
    block(0xebc6,0x200,0);
    struct move_context c;
    int ok=terrain_query(&p,&c);
    record(ok);
    if(boundary){assert(!ok);edges++;continue;}
    if(!ok || c.surface!=ram[0x2728] || c.layer!=ram[0x2729] ||
       p.terrain!=ram[0x272a] || c.link!=ram[0x272b]) {
      fprintf(stderr,"terrain %u ok=%d got %x %x %x %x want %08x\n",i,ok,c.surface,c.layer,p.terrain,c.link,m68k_read_memory_32(0xff2728));abort();
    }
    record(m68k_read_memory_32(0xff2728));hits++;
  }
  assert(sig==0x59dff84fu);
  printf("PASS terrain %u hits %u boundaries signature %08x\n",hits,edges,sig);
  sig=2166136261u;
  unsigned transfers=0;
  for(unsigned test=0;test<20;test++) {
    struct world w={0};
    const uint8_t *map=rom+WORLD_BASE;
    unsigned page=world_pages[test%10],token=world_tokens[test%10];
    p=player_seed();p.obj[3]=page;p.obj[5]=85;p.obj[8]=170;
    memcpy(o,p.obj,sizeof p.obj);
    ram[0x274f]=ram[0x5d8]=0;
    memset(ram+0x2894,0,6);
    ram[0x2730]=0;ram[0x2731]=0x30;
    call_rom(0xea64);
    for(unsigned tick=0;tick<42;tick++) {
      if(!tick || tick==(test<10?1:24)) {
        ram[0x272d]=page;
        m68k_set_reg(M68K_REG_D0,token);
        call_rom(0x10776);
        int result=world_enter(&w,&p,map,rom+0x30000,page,token);
        assert(result>=0);
        transfers+=result;
        assert(!memcmp(w.saved,ram+0x2894,6) && w.camera==ram[0x5d8]);
        assert(!memcmp(o,p.obj,56));
      }
      call_rom(0x13354);call_rom(0x13400);
      world_tick(&w,map);
      assert(w.count==ram[0x274f]);
      assert(!memcmp(w.flags,ram+0x291e,10));
      assert(!memcmp(w.anim,ram+0x3ad7,13*w.count));
      record(w.count);
      for(unsigned j=0;j<10;j++)record(ram[0x291e + j]);
      for(unsigned j=0;j<13*w.count;j++)record(ram[0x3ad7+j]);
      for(unsigned j=0;j<56;j++)record(o[j]);
    }
  }
  printf("PASS world 840 ticks, %u transfers, %08x\n",transfers,sig);
  assert(sig==0x0a9fc0fdu && transfers==14);
  /* Start at a real column on page 2; let FA4C invoke 10776 itself. */
  struct world live={0};
  p=player_seed();p.obj[6]=230;p.obj[22]&=~16;
  ram[0x274f]=0;call_rom(0xea64);
  memcpy(o,p.obj,56);
  for(int n=0;n<2;n++) {
    struct move_context c;
    assert(terrain_query(&p,&c) && c.link==128 && c.surface==0x36);
    call_rom(0xebc6);
    behavior_velocity(p.obj,0xfe00,0);setle(11,0xfe00);setle(13,0);
    call_rom(0xfa4c);
    assert(player_move(&p,&c)==MOVE_LINK);
    assert(world_enter(&live,&p,rom+WORLD_BASE,rom+0x30000,p.obj[3],c.link)==n);
    assert(!memcmp(o,p.obj,56));
    world_tick(&live,rom+WORLD_BASE);call_rom(0x13354);call_rom(0x13400);
  }
  assert(o[3]==10 && o[6]==0xe6 && o[9]==0xef);
  puts("PASS terrain -> FA4C -> 10776 -> page 10");
  struct level_map level;
  memcpy(level.index,rom+MAP_INDEX,sizeof level.index);
  memcpy(level.packed,rom+MAP_PACKED,sizeof level.packed);
  sig=2166136261u;
  for(unsigned i=0;i<24;i++) {
    unsigned offset=pl_be(level.packed+2*i);
    m68k_set_reg(M68K_REG_A0,MAP_PACKED+50+offset);
    m68k_set_reg(M68K_REG_A1,0xff5252);
    call_rom(0xdf5e);
    if(!level_block(&level,i)){fprintf(stderr,"decode failed %u\n",i);abort();}
    assert(!memcmp(level.blocks[i],ram+0x5252,512));
    for(unsigned j=0;j<512;j++)record(ram[0x5252+j]);
    unsigned size=pl_be(level.packed+2*i+2)-offset;
    for(unsigned n=0;n<size;n++)assert(!map_unpack(level.packed+50+offset,n,level.blocks[i]));
  }
  assert(sig==0x325770ddu);
  printf("PASS 24 map blocks %08x\n",sig);
  assert(!level_block(&level,24));
  for(unsigned area=0;area<5;area++) {
    const uint8_t *d=rom+MAP_INDEX+12*area;
    m68k_set_reg(M68K_REG_A4,0x6ce8+pl_be(d+4));
    m68k_set_reg(M68K_REG_A3,0x6ce8+pl_be(d+6));
    m68k_set_reg(M68K_REG_D7,d[8]*d[9]-1);
    m68k_write_memory_32(0xff065a,MAP_PACKED);
    m68k_write_memory_32(0xff0666,MAP_PACKED+50);
    block(0x6f10,0x6f6e,0);
    for(unsigned page=0;page<d[9];page++)
      for(unsigned layer=0;layer<2;layer++) {
        const uint8_t *ptr=level_page(&level,area,page,layer);
        assert(ptr && !memcmp(ptr,ram+0x5252+512*(page*2+layer),512));
      }
    assert(!level_page(&level,area,d[9],0));
  }
  puts("PASS all five area layouts");
  struct tile_bank tiles;
  for(unsigned i=0;i<2;i++) {
    unsigned addr=tile_addr[i];
    m68k_set_reg(M68K_REG_A0,addr);
    m68k_set_reg(M68K_REG_A1,0xff5252);
    call_rom(0xdf5e);
    assert(tile_decode(&tiles,rom+addr,i));
    assert(sizeof tiles<=40000);
    for(unsigned j=0;j<tiles.bytes;j++){
      assert(tiles.pixels[2*j]==(ram[0x5252+j]>>4));
      assert(tiles.pixels[2*j+1]==(ram[0x5252+j]&15));
    }
    printf("PASS graphics %u: %u patterns\n",i,tiles.bytes/32);
  }
  for(unsigned i=0;i<2;i++) {
    m68k_set_reg(M68K_REG_A0,0x8c81e + 32*i);
    m68k_set_reg(M68K_REG_D0,2+i);
    call_rom(0xb884);
  }
  assert(!memcmp(ram+0x368,rom+0x8c81e,64));
  tile_palette(&tiles,rom+0x8c81e);
  for(unsigned i=0;i<32;i++){
    unsigned c=m68k_read_memory_16(0xff0368+2*i);
    assert(tiles.red[32+i]==((c>>1)&7)*255/7 && tiles.green[32+i]==((c>>5)&7)*255/7 && tiles.blue[32+i]==((c>>9)&7)*255/7);
  }
  for(unsigned i=0;i<65536;i+=0x800){
    for(unsigned layer=0;layer<2;layer++){
      unsigned a=0xbb7a+32*layer+((i>>11)&3)*8,v=i;
      for(unsigned j=0;j<4;j++){
        v+=m68k_read_memory_16(a+2*j);
        assert(tile_word(i,layer,j&1,j>>1)==(uint16_t)v);
      }
    }
  }
  puts("PASS palette + metatile permutations");
  static uint8_t view[320*224];
  assert(tile_decode(&tiles,rom+tile_addr[0],0));
  sig=2166136261u;
  for(unsigned i=0;i<128;i++) {
    assert(tile_view(&level,&tiles,0,(i*31)%1217,i%33,view));
    for(unsigned j=0;j<sizeof view;j++)record(view[j]);
  }
  assert(sig==0x7302c116u);
  printf("PASS 128 clipped viewports %08x, tile bank %zu bytes\n",sig,sizeof tiles);
  for(unsigned i=0;i<4096;i++) {
    unsigned addr=0xb6832+(rom[0xf70f4+i]<<16)+map_be(rom+0xf80f4+i*2);
    m68k_set_reg(M68K_REG_A0,addr);
    m68k_set_reg(M68K_REG_A4,0x798c);
    m68k_set_reg(M68K_REG_A5,0x7aa2);
    m68k_set_reg(M68K_REG_A6,0x7b2c);
    m68k_set_reg(M68K_REG_D2,0);
    block(0x7978,0x7bb0,0);
    uint8_t bytes[128];
    assert(actor_pattern(rom,sizeof rom,i,bytes));
    assert(!memcmp(bytes,ram+0xab72,128));
  }
  assert(!actor_pattern(rom,sizeof rom,4096,ac.pixels));
  assert(!actor_pattern(rom,0xf70f4,0,ac.pixels));
  puts("PASS all 4096 original pattern decoder entries");
  struct play_camera cam={0};
  memset(ram+0x2866,0,0x26);
  m68k_write_memory_32(0xff26aa,0x17879);
  ram[0x2730]=0;ram[0x2731]=0x30;
  p=player_seed();
  for(unsigned i=0;i<1200;i++) {
    unsigned x=i<600?3*i:3*(1199-i);
    if(x>1535)x=1535;
    p.obj[3]=p.obj[7]=x>>8;p.obj[6]=x;
    p.obj[9]=145+(i%95);
    memcpy(o,p.obj,56);
    call_rom(0xfe26);call_rom(0xfee4);call_rom(0xfd1a);
    play_follow(&cam,&p,6,0);
    if(cam.x!=pl_le(ram+0x2866) || cam.y!=pl_le(ram+0x2868)) {
      fprintf(stderr,"camera %u %u/%u %u/%u\n",i,cam.x,pl_le(ram+0x2866),cam.y,pl_le(ram+0x2868));abort();
    }
  }
  puts("PASS 1200 camera updates against FE26/FEE4/FD1A");
  /* Use a real descending player, including the animation row selected by
   * the jump. Exercise $109D8 through its final movement, not just gravity. */
  static struct play_state jump;
  assert(play_init(&jump,rom));
  for(unsigned i=0;i<20;i++){
    if(i==3)play_key(&jump,'c');
    assert(!play_step(&jump));
  }
  assert(jump.player.obj[21]==2 && pl_le(jump.player.obj+13)==0x60);
  unsigned landed=0;
  static const uint8_t floors[]={1,0,0x80,0x24,0x22,0x23,0x38,0x39,0x50,0x5f,
                                 0x14,0x15,0x1c,0x1d,0x31,1};
  for(unsigned i=0;i<32768;i++) {
    p=jump.player;
    struct behavior_env e={.jump_y=215+(i>>10),.stage=0};
    p.terrain=floors[i%16];
    struct move_context contact={p.terrain,(i>>4)&3,0};
    p.obj[29]=((i>>6)&3)*2;p.obj[22]=(i>>8&1)*16;
    p.obj[9]=200+((i>>9)&7);p.obj[8]=(i*73)&255;
    p.obj[6]=(i&1)?3:251;
    uint16_t vy=(i>>12)*0x239+(i&127);
    if((i&1023)==0)vy=0;
    if((i&1023)==1)vy=0xffff;
    behavior_velocity(p.obj,0x200,vy);
    memcpy(o,p.obj,sizeof p.obj);setle(58,e.jump_y);
    ram[0x2767]=e.stage;ram[0x2728]=ram[0x272a]=p.terrain;
    ram[0x2729]=contact.layer;ram[0x272b]=contact.link;
    m68k_set_reg(M68K_REG_D0,vy);
    call_rom(0x109d8);
    unsigned next=player_descend(&p,&e,&contact,rom+0x30000);
    if(next==BEHAVIOR_MOVE)next=player_move(&p,&contact);
    if(next || memcmp(o,p.obj,56)) {
      fprintf(stderr,"air case %u terrain %x vy %x next %x\n",i,p.terrain,vy,next);
      for(int j=0;j<56;j++)if(p.obj[j]!=o[j])fprintf(stderr," +%x got %x want %x\n",j,p.obj[j],o[j]);
      abort();
    }
    landed+=o[21]!=2;
  }
  printf("PASS 32768 airborne cases, %u handler changes\n",landed);

  static struct play_state walk;
  assert(play_init(&walk,rom));
  memset(ram,0,sizeof ram);
  memcpy(ram+0x690,level_columns,sizeof level_columns);
  m68k_write_memory_32(0xff26aa,0x17879);
  ram[0x2b06]=0x64;ram[0x2b07]=0xad; /* $3AD5F callback */
  for(unsigned i=0;i<120;i++) {
    walk.pad=i>=10 && i<100?8:0;
    p=walk.player;
    memcpy(o,p.obj,sizeof p.obj);
    ram[0x26a1]=p.prev;ram[0x27af]=p.latch;
    ram[0x26a6]=i%4;ram[0x26a7]=i&1;
    struct player_script script={.timer=ram[0x26a6],.held=ram[0x26a7]};
    m68k_write_memory_16(0xff269a,t2_pad(walk.pad));
    call_rom(0xf1e0);
    struct move_context contact;
    int result;
    assert(!player_script_tick(&p,&script,rom+0x30000,t2_pad(walk.pad),&contact,&result));
    if(memcmp(o,p.obj,56) || p.event!=ram[0x26b9] || p.cmd!=ram[0x269e]) {
      fprintf(stderr,"script tick %u event %x/%x cmd %x/%x terrain %x/%x\n",i,p.event,ram[0x26b9],p.cmd,ram[0x269e],p.terrain,ram[0x272a]);
      abort();
    }
    assert(script.timer==ram[0x26a6] && script.held==ram[0x26a7]);
    assert(!play_step(&walk));
  }
  puts("PASS 120 native walk script calls vs $F1E0");
  /* Execute actual script commands up to the two $06 return opcodes. */
  for(unsigned i=0;i<512;i++) {
    struct player victim=player_seed();
    struct player_script hits={.pending71=i>>8};
    victim.obj[27]=ram[0x2bd6]=(uint8_t)i;
    ram[0x2aab]=0xa1 | (hits.pending71<<1);
    m68k_set_reg(M68K_REG_SP,0xffef00);
    m68k_set_reg(M68K_REG_A4,0x3eec6);
    for(unsigned steps=0;;steps++) {
      assert(steps<5);
      block(0x1172c,0x1172c,0);
      unsigned pc=m68k_get_reg(NULL,M68K_REG_A4)&0xffffff;
      if(pc==0x394af || pc==0x3eed6)break;
    }
    world_hit(&victim,&hits);
    assert(victim.obj[27]==ram[0x2bd6]);
    assert(ram[0x2aab]==(0xa1 | (hits.pending71<<1)));
  }
  puts("PASS $3EEC6: 256 health values x 2 flag states");
  static const uint8_t edge[]={0,11,12,31,32,61,62,230,231,255};
  unsigned checks=0;
  for(unsigned i=0;i<3840;i++) {
    struct player victim=player_seed();
    unsigned type=(i&1)?0x25:0x20;
    unsigned distance=(unsigned[]){5,6,25,26}[(i>>1)&3];
    unsigned flags=i&8,padword=(i&16)?4:0;
    victim.obj[35]=ram[0x2bde]=(i&32)?4:0;
    victim.obj[9]=ram[0x2bc4]=(i&64)?224:223;
    victim.obj[3]=ram[0x2bbe]=1+(i/128)%3;
    victim.obj[6]=ram[0x2bc1]=edge[i/384];
    ram[0x269b]=padword;o[28]=flags;o[30]=1;setle(31,distance);
    m68k_set_reg(M68K_REG_A5,0xff3000);
    m68k_set_reg(M68K_REG_A4,type==0x20?0x3eeb1:0x3ef0c);
    for(unsigned steps=0;;steps++) {
      assert(steps<12);
      block(0x1172c,0x1172c,0);
      unsigned pc=m68k_get_reg(NULL,M68K_REG_A4)&0xffffff;
      if(pc==0x3eeba || pc==0x3ef7d || pc==0x3eebd || pc==0x3eef6 || pc==0x3ef15) {
        int expected=pc==0x3eeba || pc==0x3ef7d;
        assert(world_attack(type,distance,flags,&victim,padword)==expected);
        checks++;break;
      }
    }
  }
  printf("PASS %u object attack gates vs ROM\n",checks);
}
