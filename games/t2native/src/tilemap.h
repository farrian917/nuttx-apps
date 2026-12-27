#ifndef NATIVE_TILEMAP_H
#define NATIVE_TILEMAP_H
#include <stdint.h>
#include <string.h>

/* 8-bit RGB332 tiles. The synthetic night dock is a test fixture. */
enum { MAP_COLS=96, MAP_ROWS=14, MAP_WIDTH=16*MAP_COLS,
       MAP_END=MAP_WIDTH-320, TILE_FLOOR=12, TILE_BLOCK=16, TILE_LEDGE, TILE_COUNT };
struct tilemap
{
  _Alignas(4) uint8_t atlas[TILE_COUNT][16][16];
  uint8_t cells[MAP_ROWS][MAP_COLS];
};

static inline int camera_follow(int camera, int center)
{
  if(center<camera+128)camera=center-128;
  if(center>camera+192)camera=center-192;
  return camera<0 ? 0 : camera>MAP_END ? MAP_END : camera;
}

static inline void map_init(struct tilemap *m)
{
  for(int y=0;y<16;y++)for(int x=0;x<16;x++)
    {
      int win=(x%8>=2 && x%8<=5 && y%8>=2 && y%8<=5);
      int glow=win && (x<8 || y>=8);
      m->atlas[TILE_BLOCK][y][x]=y==0 || x==0 ? 0xff :
          y==15 || x==15 ? 0x20 : x==y || x+y==15 ? 0xf4 : 0xa8;
      m->atlas[TILE_LEDGE][y][x]=y<2 ? 0x1f : y<5 ? 0x12 : 0x01;
      m->atlas[0][y][x]=0x02;
      m->atlas[1][y][x]=0x23;
      m->atlas[2][y][x]=0x47;
      m->atlas[3][y][x]=0x6b;
      m->atlas[4][y][x]=x==7 && y==5 ? 0xb7 : 0x02;
      m->atlas[5][y][x]=win ? 0x25 : 0x01;
      m->atlas[6][y][x]=glow ? 0xf5 : 0x01;
      m->atlas[7][y][x]=glow ? 0x1b : 0x01;
      m->atlas[8][y][x]=y==0 ? 0x97 : y<3 ? 0x4a : 0x01;
      m->atlas[9][y][x]=y==1 || y==8 || x==1 ? 0x4a : 0x01;
      m->atlas[10][y][x]=y==0 || x==0 ? 0x01 : 0x25;
      m->atlas[11][y][x]=y==0 || x==0 ? 0x01 : (x==y || x+y==15 ? 0xb1 : 0x68);
      m->atlas[TILE_FLOOR][y][x]=y==0 ? 0xdf : y<8 ? 0x6e :
                          (((x+y)&8) ? 0xf0 : 0x20);
      m->atlas[13][y][x]=x==0 || y==0 ? 0x01 : y==2 ? 0x4a : 0x25;
      m->atlas[14][y][x]=x<3 || x>12 ? 0x01 : y%4==0 ? 0x49 : 0x25;
      m->atlas[15][y][x]=y<3 ? 0x1f : x==0 || y==15 ? 0x01 : 0x05;
    }
  for(int col=0;col<MAP_COLS;col++)
    {
      int block=col/5;
      int roof=3+(block*7+block/3)%6;
      for(int row=0;row<MAP_ROWS;row++)
        {
          int id=row<3 ? ((row*3+col)%11==0 ? 4 : 0) : row<5 ? 1 : row<7 ? 2 : 3;
          if(col%5!=4 && row>=roof)
            id=row==roof ? 8 : (col+row*3)%4 ? 5 : 6+block%2;
          if(row==10)id=9;
          if(row==11)id=col%13<3 ? 11 : col%7==0 ? 14 : 10;
          if(row==12)id=col%9==0 ? 15 : 13;
          if(row==13)id=TILE_FLOOR;
          if((col>=20 && col<24 && row>=11 && row<13) ||
             (col>=48 && col<52 && row>=10 && row<13) ||
             (col>=73 && col<78 && row==12))id=TILE_BLOCK;
          if((col>=32 && col<39 && row==10) ||
             (col>=53 && col<59 && row==8) ||
             (col>=61 && col<67 && row==10))id=TILE_LEDGE;
          m->cells[row][col]=(uint8_t)id;
        }
    }
}

/* Build one extra tile only for fractional tile offsets, then clip.
 * The last legal camera position is tile aligned. */
static inline void map_draw(const struct tilemap *m, uint8_t *dst, int camera)
{
  _Alignas(4) uint8_t line[336];
  const int shift=camera%16;
  for(int y=0;y<224;y++)
    {
      const uint8_t *ids=&m->cells[y/16][camera/16];
      for(int i=0;i<20+(shift!=0);i++)
        __builtin_memcpy(line+i*16,m->atlas[ids[i]][y%16],16);
      memcpy(dst+y*320,line+shift,320);
    }
}
#endif
