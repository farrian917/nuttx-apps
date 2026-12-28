/* Host-only native animation regression. Optional second argument writes
 * 320x224 RGB24 frames (one per tick). No emulator or captured images. */
#include <assert.h>
#include <stdio.h>
#include <animation.h>
#include <terrain.h>
static uint8_t rom[1048576],bg[320*224];
static struct actor_cache actor;
static struct tile_bank tiles;
static struct level_map level;
int main(int argc,char **argv)
{
  assert(argc==2 || argc==3);
  FILE *in=fopen(argv[1],"rb");
  assert(in && fread(rom,1,sizeof rom,in)==sizeof rom && fgetc(in)==EOF);
  fclose(in);
  FILE *out=argc==3?fopen(argv[2],"wb"):NULL;
  assert(argc==2 || out);
  memcpy(level.index,rom+MAP_INDEX,sizeof level.index);
  memcpy(level.packed,rom+MAP_PACKED,sizeof level.packed);
  for(unsigned i=0;i<24;i++)assert(level_block(&level,i));
  assert(tile_decode(&tiles,rom+tile_addr[0],0));
  tile_palette(&tiles,rom+0x8c81e);
  actor_palette(&tiles,rom+0xfa0f6);
  struct tile_cache cache={0};
  struct player p=player_seed();
  struct behavior_env env={0};
  unsigned changes=0,previous=0;
  uint32_t sig=2166136261u;
  for(unsigned n=0;n<120;n++) {
    struct move_context contact;
    assert(terrain_query(&p,&contact));
    unsigned pad=t2_pad(n>=10 && n<100?8:0);
    int rc=player_tick(&p,rom+0x30000,pad);
    assert(rc>=0 && rc!=2);
    env.directions=(uint8_t)pad;
    unsigned next=player_dispatch(&p,&env);
    if(next==BEHAVIOR_MOVE)next=player_move(&p,&contact);
    if(next){fprintf(stderr,"tick %u continuation %x\n",n,next);return 1;}
    unsigned cx=pl_le(p.obj+6)-128;
    assert(tile_scroll(&cache,&level,&tiles,0,cx,31,bg)>=0);
    int count=actor_frame(&actor,rom,sizeof rom,&p,0,cx,31);
    assert(count>0);
    if(previous!=pl_le(p.obj+1))changes++;
    previous=pl_le(p.obj+1);
    for(unsigned y=0;y<224;y++) {
      uint8_t line[320],rgb[960];
      assert(sprite_line(&cache,y,actor.parts,count,actor.pixels,sizeof actor.pixels,line));
      for(unsigned x=0;x<320;x++) {
        unsigned k=line[x];sig=(sig^k)*16777619u;
        if(out){rgb[3*x]=tiles.red[k];rgb[3*x+1]=tiles.green[k];rgb[3*x+2]=tiles.blue[k];}
      }
      if(out)assert(fwrite(rgb,1,sizeof rgb,out)==sizeof rgb);
    }
  }
  if(out)assert(!fclose(out));
  printf("native 120 ticks: %u poses, %u pattern loads, x=%u sig=%08x\n",changes,actor.loads,pl_le(p.obj+6),sig);
  assert(changes==32 && actor.loads==34 && pl_le(p.obj+6)==945 && sig==0xbc29c835u);
}
