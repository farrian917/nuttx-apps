#ifndef NIGHT_DOCK_COLLISION_H
#define NIGHT_DOCK_COLLISION_H
#include "sim.h"
#include "tilemap.h"

/* Sprite origin is the top left. The body excludes the weapon and margins.
 * All tests use world coordinates and half-open pixel bounds. */
enum { BODY_X=16, BODY_Y=8, BODY_W=24, BODY_H=48, DOCK_FOOT=56 };

static inline int dock_solid(const struct tilemap *m,int x,int y,int w,int h)
{
  if(x<0 || y<0 || x+w>MAP_WIDTH || y+h>16*MAP_ROWS)return 1;
  for(int row=y/16;row<=(y+h-1)/16;row++)
    for(int col=x/16;col<=(x+w-1)/16;col++)
      {
        int id=m->cells[row][col];
        if(id==TILE_BLOCK || id==TILE_FLOOR)return 1;
      }
  return 0;
}

static inline int dock_supported(const struct tilemap *m,const struct sim *s)
{
  int x=s->x+BODY_X, y=s->y+DOCK_FOOT;
  if(dock_solid(m,x,y,BODY_W,1))return 1;
  /* A one-way surface catches feet only when crossing its top. */
  if(y%16==0)
    for(int col=x/16;col<=(x+BODY_W-1)/16;col++)
      if(m->cells[y/16][col]==TILE_LEDGE)return 1;
  return 0;
}

static inline void dock_walk(const struct tilemap *m,struct sim *s,int dx)
{
  int dir=dx<0 ? -1 : 1;
  if(dx)s->left=dx<0;
  while(dx)
    {
      int x=s->x+dir;
      if(x<0 || x>MAP_WIDTH-56 ||
         dock_solid(m,x+BODY_X,s->y+BODY_Y,BODY_W,BODY_H))break;
      s->x=x;
      dx-=dir;
    }
}

static inline void dock_input(const struct tilemap *m,struct sim *s,int key)
{
  switch(key)
    {
    case 'a': case 'A': dock_walk(m,s,-5); break;
    case 'd': case 'D': dock_walk(m,s,5); break;
    case 'w': case 'W':
      if(!s->vy4 && dock_supported(m,s))
        {
          s->vy4=-21;
          s->remainder4=0;
        }
      break;
    case 'f': case 'F':
      if(s->bx<0)
        {
          sim_input(s,'f',MAP_WIDTH,56,56);
          /* Start inside the body edge so a flush wall cannot be skipped. */
          s->bx=s->x+BODY_X+(s->left ? 0 : BODY_W-5);
        }
      break;
    }
}

static inline void dock_tick(const struct tilemap *m,struct sim *s,int drive)
{
  dock_walk(m,s,drive);
  if(s->vy4 || !dock_supported(m,s))
    {
      s->remainder4+=s->vy4;
      if(s->vy4<32)s->vy4++;
      while(s->remainder4>=4 || s->remainder4<=-4)
        {
          int dir=s->remainder4>0 ? 1 : -1;
          if(dir>0 ? dock_supported(m,s) :
             dock_solid(m,s->x+BODY_X,s->y+BODY_Y-1,BODY_W,1))
            {
              s->vy4=s->remainder4=0;
              if(dir>0)s->landings++;
              break;
            }
          s->y+=dir;
          s->remainder4-=dir*4;
        }
      if(s->vy4>0 && dock_supported(m,s))
        {
          s->vy4=s->remainder4=0;
          s->landings++;
        }
    }
  /* Five-pixel shot moves four pixels per tick; sweep the full interval. */
  if(s->bx>=0)
    {
      int x=s->bx+(s->dx<0 ? s->dx : 0);
      if(x<0 || x+9>MAP_WIDTH)s->bx=-1;
      else if(dock_solid(m,x,s->by,9,2))
        {
          s->bx=-1;
          s->hits++;
        }
    }
  /* The legacy airborne counter is never set in Dock mode. */
  sim_step(s,MAP_WIDTH);
}
#endif
