#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "m68k.h"
#include "t2gen_vdp.h"
static uint8_t rom[1048576],ram[65536];
static unsigned th=64,pad,frame;
#include <string.h>
#include <terrain.h>
#include <animation.h>
#include <airborne.h>
#include <world_hit.h>
static struct player_script counters;
static unsigned gates,hits,expected_hit,hit_hp;
static void observe_attack(void)
{
  unsigned pc=m68k_get_reg(NULL,M68K_REG_A4)&0xffffff;
  if(pc==0x3eeb1 || pc==0x3ef0c){
    const uint8_t *o=ram+(m68k_get_reg(NULL,M68K_REG_A5)&65535);
    struct player victim={0};
    memcpy(victim.obj,ram+0x2bbb,sizeof victim.obj);
    assert(!expected_hit);
    expected_hit=world_attack(o[0],pl_le(o+31),o[28],&victim,map_be(ram+0x269a));
    gates++;
  }else if(pc==0x3eec6){
    assert(expected_hit);expected_hit=0;
    struct player victim={0};
    victim.obj[27]=ram[0x2bd6];
    world_hit(&victim,&counters);
    hit_hp=victim.obj[27];hits++;
  }
}
static struct player predicted;
static unsigned starts71,returns71[2];
static unsigned script_return,script_checks,reentries,skipped;
static struct move_context script_contact;
static void observe_script(unsigned a)
{
  const uint8_t *o=ram+0x2bbb;
  if(script_return && a==script_return){
    assert(!memcmp(predicted.obj,o,sizeof predicted.obj));
    assert(predicted.cmd==ram[0x269e] && predicted.event==ram[0x26b9]);
    assert(predicted.latch==ram[0x27af] && predicted.terrain==ram[0x272a]);
    assert(counters.timer==ram[0x26a6] && counters.held==ram[0x26a7]);
    assert(counters.pending71==((ram[0x2aab]>>1)&1));
    if(counters.active71)assert(!memcmp(counters.saved,ram+0x2b29,7));
    script_checks++;script_return=0;return;
  }
  if(a!=0xf1e0 || (m68k_get_reg(NULL,M68K_REG_A5)&65535)!=0x2bbb || o[0]!=1)return;
  if(script_return){reentries++;return;}
  if((ram[0x2aab]&0x20) || (ram[0x2aa8]&2)){skipped++;return;}
  memcpy(predicted.obj,o,sizeof predicted.obj);
  predicted.prev=ram[0x26a1];predicted.latch=ram[0x27af];predicted.mode=ram[0x260]|ram[0x261];
  unsigned padword=map_be(ram+0x269a);
  counters.timer=ram[0x26a6];counters.held=ram[0x26a7];
  assert(counters.pending71==((ram[0x2aab]>>1)&1));
  if(counters.pending71){assert(hit_hp==o[27]);starts71++;}
  if(pl_le(o+38)==0x97eb)returns71[0]++;
  if(pl_le(o+38)==0x97f8)returns71[1]++;
  int result;
  assert(!player_script_tick(&predicted,&counters,rom+0x30000,padword,&script_contact,&result));
  script_return=m68k_read_memory_32(m68k_get_reg(NULL,M68K_REG_A7))&0xffffff;
}
static struct player falling;
static unsigned air_return,air_checks;
static struct actor_cache actors;
static unsigned actor_checks,actor_parts,start_sat;
static int parts;
static struct level_map level;
/* Host-only scalar oracle. Read the game's SAT and plane words independently
 * of the native map cache. The test uses the same ordering as t2gen. */
static unsigned reference_pixel(const uint8_t *v,unsigned id,unsigned x,unsigned y)
{
  unsigned n=(id&2047)*64+(y&7)*8+(x&7);
  return (v[n/2]>>((n&1)?0:4))&15;
}
static void check_sprites(const struct t2gen_vdp_s *v,const struct tile_bank *bank)
{
  static uint8_t bg[320*224],saved[320*224];
  struct tile_cache cache={0};
  assert(tile_scroll(&cache,&level,bank,0,639,31,bg)==320*224);
  memcpy(saved,bg,sizeof bg);
  struct native_sprite sp[80];
  unsigned base=(v->reg[5]&126)<<9,count=0,index=0;
  do {
    assert(index<80 && count<80);
    const uint8_t *q=v->vram+base+8*index;
    sp[count++]=(struct native_sprite){(int)(map_be(q+6)&511)-128,
      (int)(map_be(q)&511)-128,1+((q[2]>>2)&3),1+(q[2]&3),map_be(q+4)};
    index=q[3]&127;
  }while(index);
  assert(count>10);
  unsigned drawn=0,hidden=0;
  for(unsigned test=0;test<6;test++) {
    /* Original list, then clipped/overlapping variants and a clean frame. */
    if(test && test<5)for(unsigned j=0;j<count;j++){
      sp[j].x=(int[]){0,-5,307,142,142}[test]+(int)(j%3);
      sp[j].y=(int[]){0,-3,215,100,100}[test]+(int)(j%5);
      sp[j].attr=(sp[j].attr&0x67ff)|((test-1)<<11)|((j&1)<<15);
    }
    unsigned n=test==5?0:count;
    for(unsigned y=0;y<224;y++) {
      uint8_t line[322];memset(line,0xff,sizeof line);
      assert(sprite_line(&cache,y,sp,n,v->vram,sizeof v->vram,line+1));
      assert(line[0]==255 && line[321]==255);
      for(unsigned x=0;x<320;x++) {
        unsigned wx=639+x,wy=31+y,b=0,prio=0;
        for(int layer=1;layer>=0;layer--) {
          unsigned addr=0xc000+layer*8192+128*(wy>>3)+2*((wx>>3)&63);
          unsigned word=map_be(v->vram+addr);
          unsigned px=reference_pixel(v->vram,word,wx^((word&2048)?7:0),wy^((word&4096)?7:0));
          if(px && (word>>15)>=prio){b=px|((word>>9)&48);prio=word>>15;}
        }
        unsigned plane[2]={0};
        for(unsigned j=0;j<n;j++) {
          const struct native_sprite *s=&sp[j];
          int dx=(int)x-s->x,dy=(int)y-s->y;
          if(dx<0 || dy<0 || dx>=8*s->cols || dy>=8*s->rows)continue;
          if(s->attr&2048)dx=8*s->cols-1-dx;
          if(s->attr&4096)dy=8*s->rows-1-dy;
          unsigned px=reference_pixel(v->vram,s->attr+(dx/8)*s->rows+dy/8,dx,dy);
          if(px && !plane[s->attr>>15])plane[s->attr>>15]=px|((s->attr>>9)&48);
        }
        unsigned fg=plane[1]?plane[1]:prio?0:plane[0];
        drawn+=!!fg;hidden+=!!(prio && plane[0] && !plane[1]);
        assert(line[x+1]==(fg?fg:b));
      }
    }
    assert(!memcmp(bg,saved,sizeof bg));
  }
  assert(drawn && hidden);
  uint8_t out[320];
  struct native_sprite bad={0,0,1,1,1};
  assert(!sprite_line(&cache,0,&bad,1,v->vram,32,out));
  bad.cols=5;
  assert(!sprite_line(&cache,0,&bad,1,v->vram,sizeof v->vram,out));
  assert(!sprite_line(&cache,224,NULL,0,NULL,0,out));
  printf("PASS %u sprites, 6 frames, %u drawn, %u occluded\n",count,drawn,hidden);
}
static unsigned loaded;
static unsigned query_count, pending_query;
static struct player sample;
static struct move_context contact;
static struct player motion;
static unsigned end_move,move_count,page_count,position_count,move_links;
static void observe_move(unsigned pc)
{
  const uint8_t *o=ram+0x2bbb;
  if(pc==0xfa4c && (m68k_get_reg(NULL,M68K_REG_A5)&65535)==0x2bbb && o[0]==1)
    {
      assert(!end_move && m68k_read_memory_32(0xff26aa)==0x17879);
      memcpy(motion.obj,o,sizeof motion.obj);
      motion.terrain=ram[0x272a];
      struct move_context c={ram[0x2728],ram[0x2729],ram[0x272b]};
      end_move=player_move(&motion,&c);
      assert(end_move!=MOVE_BAD_PAGE);
      if(end_move)move_links++;
      else end_move=m68k_read_memory_32(m68k_get_reg(NULL,M68K_REG_A7))&0xffffff;
      page_count+=motion.obj[3]!=o[3];
      position_count+=memcmp(motion.obj+5,o+5,6)!=0;
    }
  else if(end_move && pc==end_move)
    {
      if(memcmp(motion.obj,o,sizeof motion.obj))
        {
          fprintf(stderr,"movement mismatch at frame %u\n",frame);
          abort();
        }
      move_count++;end_move=0;
    }
}

static unsigned boundary,dispatches,seen[73];
static struct player predicted;
static struct behavior_env env;
static void observe_dispatch(unsigned pc)
{
  const uint8_t *o=ram+0x2bbb;
  if(pc==0xf880 && (m68k_get_reg(NULL,M68K_REG_A5)&65535)==0x2bbb && o[0]==1) {
    assert(!boundary && o[21]<=72);
    memcpy(predicted.obj,o,sizeof predicted.obj);
    predicted.latch=ram[0x27af];predicted.terrain=ram[0x272a];
    env=(struct behavior_env){pl_le(o+58),ram[0x269b],ram[0x2767],ram[0x28cf],ram[0x26ba],ram[0x26bb]};
    boundary=player_dispatch(&predicted,&env);
    if(!boundary)boundary=m68k_read_memory_32(m68k_get_reg(NULL,M68K_REG_A7))&0xffffff;
    seen[o[21]]++;
  } else if(boundary && pc==boundary) {
    assert(!memcmp(predicted.obj,o,sizeof predicted.obj));
    assert(env.jump_y==pl_le(o+58) && predicted.latch==ram[0x27af]);
    assert(env.request==ram[0x28cf] && env.ba==ram[0x26ba] && env.bb==ram[0x26bb]);
    dispatches++;boundary=0;
  }
}

static struct player p;
static unsigned selected,advanced,changed,chain,actions[256],states[256];
static int phase;
static void player_trace(unsigned pc)
{
  unsigned addr=m68k_get_reg(NULL,M68K_REG_A5)&65535;
  if(addr!=0x2bbb || ram[addr]!=1)return;
  uint8_t *o=ram+addr;
  if(pc==0xf532 || pc==0xf25a) {
    assert(!phase);
    memcpy(p.obj,o,sizeof p.obj);
    p.prev=ram[0x26a1];p.latch=ram[0x27af];p.mode=ram[0x260]|ram[0x261];
    p.terrain=ram[0x272a];
    if(pc==0xf532) {
      phase=1;
      p.event=player_select(&p,rom+0x30000,(ram[0x269a]<<8)|ram[0x269b]);
    } else {
      phase=2;p.event=ram[0x26b9];
      int rc=player_advance(&p,rom+0x30000);
      assert(rc>=0);changed+=rc>0;chain+=rc==2;
    }
  } else if(phase==1 && pc==0xf52a) {
    unsigned expected=m68k_get_reg(NULL,M68K_REG_D0)&255;
    if(p.event!=expected || p.cmd!=ram[0x269e] || p.latch!=ram[0x27af]) {
      fprintf(stderr,"frame %u event %x/%x cmd %x/%x latch %x/%x\n",frame,p.event,expected,p.cmd,ram[0x269e],p.latch,ram[0x27af]);abort();
    }
    selected++;actions[expected]++;phase=0;
  } else if(phase==2 && (pc==0xf2ee || pc==0xf34a || pc==0xf346)) {
    advanced++;states[o[0x15]]++;phase=0;
  } else return;
  if(!phase)for(unsigned j=0;j<sizeof p.obj;j++)if(p.obj[j]!=o[j]) {
    fprintf(stderr,"frame %u pc %x object +%x native %x expected %x\n",frame,pc,j,p.obj[j],o[j]);abort();
  }
}
unsigned m68k_read_memory_8(unsigned a){
 a&=0xffffff;
 if(a<sizeof rom)return rom[a];
 if(a>=0xff0000)return ram[a&65535];
 if(a==0xa10001)return 0xa0;
 if(a==0xa10003)return (th&64)?(0xff^(pad&15)^((pad&96)>>1)):(0xb3^(pad&19)^((pad&128)>>2));
 if(a==0xa10009)return 64;
 if(a>=0xa11100 && a<=0xa11201)return 0;
 if(a==0xc00004)return 0x34;
 if(a==0xc00005)return 0;
 return 255;
}
unsigned m68k_read_memory_16(unsigned a){
 a&=0xffffff;
 if((a==0x7458 || a==0x745c) && (m68k_get_reg(NULL,M68K_REG_A6)&65535)==0x2bbb && ram[0x2bbb]==1){
   if(a==0x7458){
     struct player actual={0};memcpy(actual.obj,ram+0x2bbb,sizeof actual.obj);
     start_sat=map_be(ram+0xa764);
     assert(map_be(ram+0x648)==384);
     parts=actor_frame(&actors,rom,sizeof rom,&actual,map_be(ram+0x3c6),map_be(ram+0x168),map_be(ram+0x16a));
     assert(parts>=0);
   }else{
     assert(start_sat+8*parts==map_be(ram+0xa764));
     for(int j=0;j<parts;j++){
       const uint8_t *q=ram+start_sat+8*j;
       const struct native_sprite *s=&actors.parts[j];
       unsigned attr=map_be(q+4),slot=((attr&2047)-1024)/4;
       assert(slot<128 && map_be(q)==s->y+128 && map_be(q+6)==s->x+128);
       assert(map_be(q+2)==0x500 && (attr&0xf800)==(s->attr&0xf800));
       assert(map_be(ram+0x9f54+slot*2)+1==actors.tag[(s->attr&2047)/4]);
       actor_parts++;
     }
     actor_checks++;
   }
 }
 if(a==0xf1e0 || (script_return && a==script_return))observe_script(a);
 if(a==0x1172c)observe_attack();
 if(a==0x6f6e && m68k_read_memory_32(0xff0666)==MAP_PACKED+50){
   unsigned area=m68k_read_memory_16(0xff03c6);
   assert(area<5);
   for(unsigned page=0;page<level.index[12*area+9];page++)
     for(unsigned layer=0;layer<2;layer++){
       unsigned slot=ram[0x5f8+16*layer+page];
       assert(slot==2*page+layer);
       assert(!memcmp(level_page(&level,area,page,layer),ram+0x5252+512*slot,512));
       loaded++;
     }
 }
 if(a==0xebc6 && (m68k_get_reg(NULL,M68K_REG_A5)&65535)==0x2bbb && ram[0x2bbb]==1){
   assert(!pending_query);
   memcpy(sample.obj,ram+0x2bbb,sizeof sample.obj);
   pending_query=terrain_query(&sample,&contact);
   assert(pending_query);
 }
 if(a==0xee4c && pending_query){
   assert(contact.surface==ram[0x2728] && contact.layer==ram[0x2729] &&
          sample.terrain==ram[0x272a] && contact.link==ram[0x272b]);
   query_count++;pending_query=0;
 }
 if(a==0x109d8 && (m68k_get_reg(NULL,M68K_REG_A5)&65535)==0x2bbb && ram[0x2bbb]==1){
   assert(!air_return);
   memcpy(falling.obj,ram+0x2bbb,sizeof falling.obj);
   falling.terrain=ram[0x272a];
   struct behavior_env e={.jump_y=pl_le(ram+0x2bbb+58),.stage=ram[0x2767]};
   struct move_context contact={ram[0x2728],ram[0x2729],ram[0x272b]};
   assert(player_descend(&falling,&e,&contact,rom+0x30000)==BEHAVIOR_MOVE);
   assert(!player_move(&falling,&contact));
   air_return=m68k_read_memory_32(m68k_get_reg(NULL,M68K_REG_A7))&0xffffff;
 }else if(air_return && a==air_return){
   assert(!memcmp(falling.obj,ram+0x2bbb,sizeof falling.obj));
   air_return=0;air_checks++;
 }
 if(a==0xfa4c || (end_move && a==end_move))observe_move(a);
 if(a==0xf880 || (boundary && a==boundary))observe_dispatch(a);
 if(a==0xf532 || a==0xf52a || a==0xf25a || a==0xf2ee || a==0xf34a || a==0xf346)player_trace(a);
 if(a>=0xc00000 && a<=0xc0001f)return (a&28)==4?t2gen_vdp_read_control():(a&28)==0?t2gen_vdp_read_data():65535;
 return m68k_read_memory_8(a)*256u+m68k_read_memory_8(a+1);
}
unsigned m68k_read_memory_32(unsigned a){return m68k_read_memory_16(a)*65536u+m68k_read_memory_16(a+2);}
void m68k_write_memory_8(unsigned a,unsigned v){a&=0xffffff;if(a>=0xff0000)ram[a&65535]=v;else if(a==0xa10003)th=v;}
void m68k_write_memory_16(unsigned a,unsigned v){a&=0xffffff;if(a>=0xc00000&&a<=0xc0001f){if((a&28)==4)t2gen_vdp_write_control(v);if(!(a&28))t2gen_vdp_write_data(v);return;}m68k_write_memory_8(a,v>>8);m68k_write_memory_8(a+1,v);}
void m68k_write_memory_32(unsigned a,unsigned v){m68k_write_memory_16(a,v>>16);m68k_write_memory_16(a+2,v);}
static uint16_t dma(uint32_t a){return m68k_read_memory_8(a)*256u+m68k_read_memory_8(a+1);}
int main(int argc,char **argv){
 FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
 memcpy(level.index,rom+MAP_INDEX,sizeof level.index);
 memcpy(level.packed,rom+MAP_PACKED,sizeof level.packed);
 for(unsigned i=0;i<24;i++)assert(level_block(&level,i));
 t2gen_vdp_reset();t2gen_vdp_set_dma_reader(dma);
 m68k_init();m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();
 int budget=0;
 for(frame=0;frame<2700;frame++){
  if(frame==1100){
    const struct t2gen_vdp_s *v=t2gen_vdp_state();
    struct tile_bank t;
    assert(tile_decode(&t,rom+tile_addr[0],0));tile_palette(&t,rom+0x8c81e);
    uint8_t view[320*224];assert(tile_view(&level,&t,0,639,31,view));
    assert(!memcmp(ram+0x328,rom+0xfa0f6,64));
    check_sprites(v,&t);
    unsigned bad=0,missing=0,diff=0;uint32_t hash=2166136261u;
    for(unsigned i=0;i<320*224;i++)hash=(hash^view[i])*16777619u;
    for(unsigned i=0;i<t.bytes;i++)diff+=((t.pixels[2*i]<<4)|t.pixels[2*i+1])!=v->vram[i];
    for(unsigned y=3;y<=31;y++)for(unsigned x=79;x<=119;x++)for(unsigned l=0;l<2;l++){
      unsigned addr=0xc000+l*8192+128*y+2*(x&63);
      unsigned ref=map_be(v->vram+addr);
      unsigned w=tile_word(map_be(level_page(&level,0,x>>5,l)+2*((y>>1)*16+((x>>1)&15))),l,x&1,y&1);
      if(w!=ref && bad++<3)printf("mismatch %x %u %u %x %x\n",addr,x,y,w,ref);
      if((w&2047)>=608)missing++;
    }
    printf("VRAM diff %u, names %u, missing %u, hash %08x\n",diff,bad,missing,hash);
    assert(!bad && !missing && !diff && hash==0x9621ebb5u);
  }
  pad=(!selected && frame%45<5 && frame>=90)?128:frame<1700?0:((unsigned[]){8,24,8,40,4,36,64,2,1,0})[(frame-1700)/40%10];
  for(int line=0;line<262;line++){
   t2gen_vdp_set_scanline(line);
   if(line==224&&t2gen_vdp_irq_enabled())m68k_set_irq(6);
   if(line==225)m68k_set_irq(0);
   budget+=488;if(budget>0)budget-=m68k_execute(budget);
  }

 }
  printf("PASS live player animation %u frames, %u pieces, %u loads\n",actor_checks,actor_parts,actors.loads);
  assert(actor_checks>100 && actor_parts>100);
  assert(!memcmp(script_events[0],rom+0x174c1,64));
  assert(!memcmp(script_events[1],rom+0x17551,64));
  printf("F1E0 matched=%u reentries=%u skipped=%u\n",script_checks,reentries,skipped);
  assert(script_checks==514 && reentries==25 && !skipped && !script_return);
  assert(gates==36 && hits==4 && !expected_hit);
  printf("$3EEC6 gates=%u hits=%u health=%u\n",gates,hits,hit_hp);
  assert(starts71==4 && returns71[0]==2 && returns71[1]==2 && !counters.active71);
  printf("$397BD starts=%u $397EB=%u $397F8=%u\n",starts71,returns71[0],returns71[1]);
  printf("selector=%u timer=%u transitions=%u immediate=%u\n",selected,advanced,changed,chain);
  for(int i=0;i<256;i++)if(actions[i]||states[i])printf("%02x events=%u handlers=%u\n",i,actions[i],states[i]);
  printf("verified dispatches=%u\n",dispatches);
  for(unsigned i=0;i<73;i++)if(seen[i])printf("slot %u: %u\n",i,seen[i]);
  printf("movement=%u positions changed=%u page changes=%u links=%u\n",move_count,position_count,page_count,move_links);
  printf("live player terrain=%u\n",query_count);
  printf("live layer slots=%u\n",loaded);assert(loaded>=12);
  assert(query_count>100 && !pending_query);
  printf("live descent checks=%u\n",air_checks);assert(air_checks && !air_return);
  assert(move_count>100 && !end_move && page_count && position_count);
  assert(dispatches>100 && !boundary);
  assert(selected>100 && advanced>100 && changed>10);
}
