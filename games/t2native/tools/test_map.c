#include <assert.h>
#include <stdio.h>
#include "tilemap.h"
static struct tilemap m;
static uint8_t screen[320*224];
int main(void)
{
  map_init(&m);
  assert(camera_follow(0,0)==0);
  assert(camera_follow(100,250)==100);
  assert(camera_follow(100,295)==103);
  assert(camera_follow(100,220)==92);
  assert(camera_follow(MAP_END,MAP_WIDTH)==MAP_END);
  for(int x=0;x<=MAP_END;x++)
    {
      map_draw(&m,screen,x);
      for(int y=0;y<224;y++)for(int i=0;i<320;i++)
        {
          int u=x+i;
          unsigned id=m.cells[y/16][u/16];
          assert(id<TILE_COUNT);
          assert(screen[y*320+i]==m.atlas[id][y%16][u%16]);
        }
    }
  printf("PASS %d camera offsets, clipping and dead zone\n",MAP_END+1);
}
