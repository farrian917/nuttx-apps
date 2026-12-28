/* Native play regression: no emulator, framebuffer or board required. */
#include <assert.h>
#include <stdio.h>
#include <play.h>
static struct play_state g;
static uint8_t rom[1048576],view[320*224];
static void test_world_bounds(void)
{
  uint8_t map[WORLD_BYTES],*dir=map+(0x17879-WORLD_BASE);
  const uint8_t *entry;
  memcpy(map,rom+WORLD_BASE,sizeof map);
  dir[2]=85;dir[4]=99; /* page zero, first flag index 10 */
  assert(world_lookup(map,0,0,&entry)<0);
  dir[2]=24;dir[4]=38; /* overlaps directory */
  assert(world_lookup(map,0,0,&entry)<0);
  dir[2]=25;dir[4]=38; /* only five bytes for the link */
  assert(world_lookup(map,0,0,&entry)<0);
  dir[4]=174; /* one past the directory window */
  assert(world_lookup(map,0,0,&entry)<0);
  dir[0]=255;
  assert(world_lookup(map,254,0,&entry)<0);

  /* Page 2 slot 0 uses animation $6353 and first frame $6475. */
  struct player p=player_seed();
  struct world w={0};
  const uint8_t *bank=rom+0x30000;
  memcpy(map,rom+WORLD_BASE,sizeof map);
  assert(world_lookup(map,2,0,&entry)==0);
  map[entry-map+1]=254; /* spawn beyond the map */
  assert(world_enter(&w,&p,map,bank,2,128)<0 && !w.count);
  memcpy(map,rom+WORLD_BASE,sizeof map);
  map[4*(entry[4]-1)]=0; /* animation below the window */
  assert(world_enter(&w,&p,map,bank,2,128)<0 && !w.count);
  memcpy(map,rom+WORLD_BASE,sizeof map);
  map[0x16353-WORLD_BASE+8]=0xff;
  assert(world_enter(&w,&p,map,bank,2,128)<0 && !w.count);
  memcpy(map,rom+WORLD_BASE,sizeof map);
  assert(world_enter(&w,&p,map,bank,2,128)==0 && w.count==1);
  map[0x16475-WORLD_BASE+2]=0x79;
  map[0x16475-WORLD_BASE+3]=0x21; /* truncated next frame */
  for(unsigned i=0;i<11;i++)world_tick(&w,map);
  assert(!w.count && !w.flags[0]);
}

int main(int argc,char **argv)
{
  assert(argc==2 || argc==3);
  FILE *in=fopen(argv[1],"rb");assert(in);
  assert(fread(rom,1,sizeof rom,in)==sizeof rom && fgetc(in)==EOF);fclose(in);
  FILE *out=argc==3?fopen(argv[2],"wb"):NULL;assert(argc==2 || out);
  test_world_bounds();
  assert(play_init(&g,rom));
  struct play_clock clk={.next=500};
  uint32_t hash=2166136261u;
  for(unsigned i=0;i<120;i++) {
    if(i==10)play_key(&g,'d');
    if(i==100)play_key(&g,'s');
    assert(play_step(&g)==0);
    /* $3A9F1: gap over surface $14 overrides right with event 8. */
    if(i==25 || i==26)assert(g.player.event==8 && !g.player.cmd);
    if(i==26)assert(g.player.obj[21]==2);
    assert(play_draw(&g,view));
    play_advance(&clk);
    assert(clk.next==500+(i+1)*1000000000ull/60);
    for(unsigned j=0;j<sizeof view;j++){
      unsigned k=view[j];
      if(j%320<32 || j%320>=288)assert(!k);
      hash=(hash^k)*16777619u;
      if(out){fputc(g.tiles.red[k],out);fputc(g.tiles.green[k],out);fputc(g.tiles.blue[k],out);}
    }
  }
  if(out)assert(!fclose(out));
  /* Default opening now includes the first NPC. */
  assert(hash==0x960d1c93u && g.encounter && g.opening.count==1);
  assert(pl_le(g.player.obj+6)==941 && g.camera.x==813 && g.camera.y==31);
  printf("play: 120 ticks x=941 camera=813,31 hash=%08x state=%zu\n",hash,sizeof g);
  /* Preserve the original background/player check independently. */
  assert(play_reset(&g));g.opening.flags=2;hash=2166136261u;
  for(unsigned i=0;i<120;i++){
    if(i==10)play_key(&g,'d');
    if(i==100)play_key(&g,'s');
    assert(!play_step(&g) && play_draw(&g,view));
    for(unsigned j=0;j<sizeof view;j++)hash=(hash^view[j])*16777619u;
  }
  assert(!g.encounter && hash==0xb912270fu);
  play_key(&g,'r');play_key(&g,'a');
  for(unsigned i=0;i<13;i++){assert(!play_step(&g));assert(play_draw(&g,view));}
  assert(g.player.obj[3]==10 && g.area==4 && !g.camera.x);
  play_key(&g,'r');assert(g.area==0 && !g.pad && g.camera.x==639);
  play_key(&g,'x');assert(g.pulse==32);
  assert(play_key(&g,'q'));
  puts("PASS transfer to single-page area, restart, controls");
  /* C from idle, then optional air steering over the page 2/3 seam. */
  for(unsigned steer=0;steer<2;steer++) {
    play_key(&g,'r');
    for(unsigned n=0;n<40;n++) {
      if(n==3)play_key(&g,'c');
      if(steer && n==14)play_key(&g,'d');
      assert(!play_step(&g));
      const uint8_t *o=g.player.obj;
      if(n==11)assert(o[21]==2 && pl_le(o+13)==0xfc00);
      if(n==18)assert(pl_le(o+8)==0xce50);
      if(n==20)assert(pl_le(o+8)==0xcf9c && pl_le(o+13)==0xec);
      if(n==26)assert(o[21]==1 && pl_le(o+8)==0xdf00 && o[3]==2+steer);
      if(n==27)assert(!pl_le(o+13) && pl_le(o+8)==0xdf00);
    }
    assert(g.player.obj[21]==(steer?4:1));
  }
  puts("PASS idle jump, airborne page crossing, landing and resumed movement");
  for(unsigned bit=0;bit<2;bit++) {
    assert(play_reset(&g));
    g.player.obj[28]=bit<<5;
    script_signal71(&g.script);script_signal71(&g.script);
    assert(!play_step(&g));
    assert(!g.script.pending71 && g.script.active71 && (g.player.obj[29]&128));
    assert(pl_le(g.player.obj+38)==0x97de && pl_le(g.player.obj+46)==0x3838);
    assert(!play_step(&g));
    assert(pl_le(g.player.obj+38)==(bit?0x97eb:0x97f8));
    assert(!play_step(&g));
    assert(!g.script.active71 && !(g.player.obj[29]&128));
    assert(pl_le(g.player.obj+38)==0xaab3 && pl_le(g.player.obj+46)==0x3836);
  }
  assert(play_reset(&g));
  script_word(g.player.obj+38,0x97f8);
  assert(play_step(&g)==0x397f8); /* no saved context */
  puts("PASS flag $71: both pose branches, return stack and orphan resume guard");
  assert(play_reset(&g));
  assert(world_queue_attack(&g.attacks,0x20,26,0)); /* miss */
  assert(world_queue_attack(&g.attacks,0x20,25,0));
  assert(world_queue_attack(&g.attacks,0x20,11,0));
  assert(!play_step(&g));
  assert(g.player.obj[27]==196 && !g.attacks.count);
  assert(g.script.pending71 && !g.script.active71);
  assert(!play_step(&g));
  assert(g.script.active71 && !g.script.pending71 && g.player.obj[27]==196);
  assert(!world_queue_attack(&g.attacks,1,1,0));
  for(unsigned i=0;i<16;i++)assert(world_queue_attack(&g.attacks,0x25,3,0));
  assert(!world_queue_attack(&g.attacks,0x25,3,0));
  assert(play_reset(&g) && !g.attacks.count && !g.script.pending71);
  puts("PASS simultaneous hits, next-tick reaction, queue bounds and reset");
}
