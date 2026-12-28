#ifndef T2_NATIVE_PLAY_H
#define T2_NATIVE_PLAY_H
#include "animation.h"
#include "encounter.h"
#include "airborne.h"

struct play_axis { unsigned speed,previous,positive; };
struct play_camera { unsigned x,y; struct play_axis horizontal,vertical; };

/* $FEE4: accelerate on growing displacement; vertical uses strict >. */
static int play_axis_step(struct play_axis *axis,int delta,int vertical)
{
  unsigned positive=delta>0,dist=positive?delta:-delta;
  if(dist && positive!=axis->positive)axis->previous=axis->speed=0;
  if(axis->previous>=127)axis->speed=15;
  if(dist>axis->previous || (!vertical && dist==axis->previous))
    {
      if(axis->previous<axis->speed)axis->speed=dist;
      else if(!axis->speed || axis->previous-axis->speed>=4)axis->speed++;
    }
  if(axis->speed>15)axis->speed=15;
  if(axis->speed>dist)axis->speed=dist;
  axis->previous=dist;axis->positive=positive;
  return positive?(int)axis->speed:-(int)axis->speed;
}

/* $FE26/$FD1A, first-level areas are one page high. */
static void play_follow(struct play_camera *c,const struct player *p,unsigned pages,int snap)
{
  int x=(int)pl_le(p->obj+6)-128,y=(int)pl_le(p->obj+9)-160;
  int end=256*((int)pages-1);
  x=x<0?0:x>end?end:x;
  y=y<0?0:y>31?31:y;
  if(snap){*c=(struct play_camera){.x=x,.y=y};return;}
  c->x+=play_axis_step(&c->horizontal,x-(int)c->x,0);
  c->y+=play_axis_step(&c->vertical,y-(int)c->y,1);
}

struct play_clock { uint64_t next; unsigned remainder; };
static inline void play_advance(struct play_clock *c)
{
  c->next+=1000000000u/60;
  c->remainder+=1000000000u%60;
  if(c->remainder>=60){c->remainder-=60;c->next++;}
}

/* Heap resident. No I/O or allocation in the simulation or renderer. */
struct play_state
{
  const uint8_t *rom;
  struct player player;
  struct player_script script;
  struct behavior_env env;
  struct world world;
  struct attack_batch attacks;
  struct npc20_slot enemy;
  int encounter;
  struct opening_script opening;
  struct game_rng rng;
  uint8_t player_surface;
  uint8_t bullet[56];
  struct play_camera camera;
  struct level_map level;
  struct tile_bank tiles;
  struct actor_cache actor;
  struct tile_cache cache;
  uint8_t background[320*224];
  unsigned area,bank,pad,pulse,stop;
};

static int play_area(struct play_state *g,unsigned area)
{
  if(area>=5)return 0;
  unsigned bank=map_be(g->level.index+12*area+10);
  if(bank!=g->bank)
    {
      if(bank>=2 || !tile_decode(&g->tiles,g->rom+tile_addr[bank],bank))return 0;
      g->bank=bank;
    }
  g->area=area;g->cache.valid=0;
  play_follow(&g->camera,&g->player,g->level.index[12*area+9],1);
  return 1;
}
static int play_reset(struct play_state *g)
{
  g->script=(struct player_script){0};
  g->player=player_seed();g->env=(struct behavior_env){0};
  g->attacks.count=0;
  g->enemy=(struct npc20_slot){0};g->encounter=0;
  g->rng=(struct game_rng){0};g->player_surface=0x80;
  g->opening=(struct opening_script){.pc=0xd667};
  memset(&g->world,0,sizeof g->world);
  g->pad=g->pulse=g->stop=0;
  return play_area(g,0);
}
/* Caller validates the complete 1 MiB ROM before invoking this function. */
static int play_init(struct play_state *g,const uint8_t *rom)
{
  memset(g,0,sizeof *g);g->rom=rom;g->bank=2;
  memcpy(g->level.index,rom+MAP_INDEX,sizeof g->level.index);
  memcpy(g->level.packed,rom+MAP_PACKED,sizeof g->level.packed);
  for(unsigned i=0;i<24;i++)if(!level_block(&g->level,i))return 0;
  tile_palette(&g->tiles,rom+0x8c81e);
  actor_palette(&g->tiles,rom+0xfa0f6);
  return play_reset(g);
}

/* Character devices do not report key-up. Latch travel until stop;
 * pulse the remaining pad buttons for one simulation tick. */
static int play_key(struct play_state *g,int key)
{
  if(key>='A' && key<='Z')key+='a'-'A';
  switch(key)
    {
      case 'q':return 1;
      case 'r':if(!play_reset(g))g->stop=BEHAVIOR_INVALID;break;
      case 'a':g->pad=4;break;
      case 'd':g->pad=8;break;
      case 's':case ' ':g->pad=0;break;
      case 'w':g->pulse|=1;break;
      case 'v':g->pulse|=2;break;
      case 'z':g->pulse|=16;break;
      case 'x':g->pulse|=32;break;
      case 'c':g->pulse|=64;break;
    }
  return 0;
}

/* A nonzero address is an untranslated continuation. Never advance the
 * state machine past it. The caller pauses and permits restart or exit. */
static unsigned play_step(struct play_state *g)
{
  struct player *p=&g->player;
  struct move_context contact;
  if(!g->area && (g->encounter || !g->enemy.obj[0]))
    {
      unsigned ret=opening_tick(&g->opening,&g->enemy,g->rom);
      if(ret)return ret;
      g->encounter=g->enemy.obj[0]==0x20;
    }
  if(g->encounter)encounter_range(g->enemy.obj,p->obj);
  unsigned old_x=pl_le(p->obj+6);
  unsigned pad=t2_pad(g->pad|g->pulse);g->pulse=0;
  int result;
  unsigned stop=player_script_tick(p,&g->script,g->rom+0x30000,pad,&contact,&result);
  if(stop)return stop;
  if(!p->obj[0])return 0xfd18;
  if(!p->obj[4])
    game_surface(&g->rng,&g->player_surface,g->rom,1,old_x,p->obj[9],
                 pl_le(p->obj+13),p->obj[21],p->terrain,contact.layer,pl_le(p->obj+38),0);
  p->prev=p->cmd;
  g->env.directions=(uint8_t)pad;
  g->env.request=0;
  unsigned next=player_dispatch(p,&g->env),page=p->obj[3];
  if(next==BEHAVIOR_AIR)next=player_descend(p,&g->env,&contact,g->rom+0x30000);
  if(next==BEHAVIOR_MOVE)next=player_move(p,&contact);
  if(next==MOVE_LINK)
    {
      if(world_enter(&g->world,p,g->rom+WORLD_BASE,g->rom+0x30000,page,contact.link)<0)
        return MOVE_LINK;
      next=0;
    }
  if(next)return next;
  if(!p->obj[0])return 0xfd18;
  /* The first-area slot is dormant across area links. */
  if(g->encounter && p->obj[4]!=g->enemy.obj[4])goto drain;
  unsigned shot_pc=g->enemy.shot.pc;
  stop=shot25_step(&g->enemy.shot,&g->attacks,old_x,p,pad);
  if(stop)return stop;
  if(g->encounter && g->enemy.shot.pc)
    {
      struct shot25 *s=&g->enemy.shot;
      uint8_t *q=g->bullet;
      if(shot_pc==0xeed7)
        {
          const uint8_t *d=g->rom+0x14552;
          memset(q,0,sizeof g->bullet);q[0]=0x25;q[17]=1;
          script_word(q+1,pl_be(d+1));script_word(q+15,pl_be(d+3));
          script_word(q+48,pl_be(d+11));
        }
      script_word(q+6,s->x);q[9]=s->y;q[22]=s->attr;
      if(encounter_pose(q,g->rom,2,1)<0)return 0xf25a;
      /* $3EF11: an unharmed target lets the shot travel until offscreen. */
      if(shot_pc==0xeef8 && s->x-g->camera.x>=255)s->pc=0;
    }
  g->enemy.value=g->env.request;
  if(g->encounter)
    {
      stop=encounter_tick(&g->enemy,&g->attacks,p->obj,g->rom,g->camera.x,g->camera.y,&g->rng);
      if(!stop && !g->enemy.obj[0])
        {
          /* $38DB6: retire only the opening slot, once. */
          g->encounter=0;
          g->opening.flags&=~2u;
          if(g->opening.count)g->opening.count--;
        }
    }
  else stop=npc20_step(&g->enemy,&g->attacks,p->obj[9]);
drain:
  world_attacks(&g->attacks,p,&g->script,pad);
  if(stop)return stop;
  world_tick(&g->world,g->rom+WORLD_BASE);
  if(g->area!=p->obj[4] || g->world.camera==2)
    {
      if(!play_area(g,p->obj[4]))return BEHAVIOR_INVALID;
      g->world.camera=0;
    }
  else play_follow(&g->camera,p,g->level.index[12*g->area+9],0);
  return 0;
}

/* H32: center 256 active columns in the existing 320-pixel presenter. */
static int play_draw(struct play_state *g,uint8_t *dst)
{
  unsigned x=g->camera.x,y=g->camera.y;
  if(tile_scroll_width(&g->cache,&g->level,&g->tiles,g->area,x,y,g->background,256)<0)return 0;
  int n=actor_frame(&g->actor,g->rom,1048576,&g->player,g->area,x,y);
  if(g->encounter && n>=0)
    {
      n=actor_append(&g->actor,g->rom,1048576,g->enemy.obj,g->area,x,y,n);
      if(n>=0 && g->enemy.shot.pc==0xeef8)
        n=actor_append(&g->actor,g->rom,1048576,g->bullet,g->area,x,y,n);
    }
  if(n<0)return 0;
  for(unsigned row=0;row<224;row++,dst+=320)
    {
      uint8_t line[320];
      if(!sprite_line(&g->cache,row,g->actor.parts,n,g->actor.pixels,sizeof g->actor.pixels,line))return 0;
      memset(dst,0,32);memcpy(dst+32,line,256);memset(dst+288,0,32);
    }
  return 1;
}
#endif
