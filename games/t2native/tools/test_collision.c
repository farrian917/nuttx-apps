#include <assert.h>
#include <stdio.h>
#include "collision.h"
static struct tilemap m;
static void run(struct sim *s,int dx,int ticks)
{
  while(ticks--)dock_tick(&m,s,dx);
}
int main(void)
{
  map_init(&m);
  struct sim s=sim_start(80,152);
  run(&s,2,120);
  assert(s.x==280 && s.y==152 && dock_supported(&m,&s));
  dock_input(&m,&s,'d'); assert(s.x==280);
  dock_input(&m,&s,'f');run(&s,0,1);
  assert(s.bx==-1 && s.hits==1);
  dock_input(&m,&s,'w');run(&s,2,20);
  int y=s.y;
  dock_input(&m,&s,'w');run(&s,0,25);
  assert(y<120 && s.y==120 && s.landings==1);
  run(&s,2,55);assert(s.y==152 && s.landings==2);
  run(&s,-2,40);assert(s.x==368);
  dock_input(&m,&s,'f');run(&s,0,1);assert(s.hits==2);
  s=sim_start(520,152);
  dock_input(&m,&s,'w');run(&s,0,50);
  assert(s.y==104 && dock_supported(&m,&s));
  run(&s,2,90);assert(s.y==152);
  s=sim_start(80,152);
  m.cells[8][6]=TILE_BLOCK;
  dock_input(&m,&s,'w');run(&s,0,10);
  assert(s.y>=136);run(&s,0,40);assert(s.y==152);
  s=sim_start(0,152);run(&s,-2,5);assert(!s.x);
  s=sim_start(MAP_WIDTH-56,152);run(&s,2,5);assert(s.x==MAP_WIDTH-56);
  puts("PASS walls, landings, edge fall, one-way, ceiling, shots, bounds");
}
