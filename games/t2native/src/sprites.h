#ifndef T2_NATIVE_SPRITES_H
#define T2_NATIVE_SPRITES_H
#include "tiles.h"

/* Front-to-back list, signed screen coordinates. attr: pattern index
 * (11 bits), X/Y flips, palette line (2 bits), high priority. */
struct native_sprite
{
  int16_t x,y;
  uint8_t cols,rows;
  uint16_t attr;
};

/* Read one wrapped background line and overlay packed 4bpp patterns.
 * dst is a separate 320-byte row. No per-frame allocations or VDP state.
 * Priority bits in the working row: 80 blocks low sprites, 40 blocks high.
 * Within each priority the first opaque sprite pixel wins. */
static inline int sprite_line(const struct tile_cache *c,unsigned y,
                              const struct native_sprite *list,unsigned count,
                              const uint8_t *patterns,size_t bytes,uint8_t *dst)
{
  struct tile_row bg=tile_scanline(c,y);
  if(!bg.first || !dst || count>80 || (count && (!list || !patterns)))return 0;
  memcpy(dst,bg.first,bg.length);
  memcpy(dst+bg.length,bg.second,320-bg.length);
  for(unsigned i=0;i<count;i++)
    {
      const struct native_sprite *s=list+i;
      if(!s->rows || !s->cols || s->rows>4 || s->cols>4)return 0;
      unsigned sy=(unsigned)((int)y-s->y);
      if(sy>=8u*s->rows)continue;
      int left=s->x<0?0:s->x,right=s->x+8*s->cols;
      if(right>320)right=320;
      if(left>=right)continue;
      if(s->attr&0x1000)sy=8*s->rows-1-sy;
      unsigned mask=(s->attr&0x8000)?0x40:0x80;
      unsigned color=((s->attr>>9)&48)|(mask|0x80);
      unsigned flip=(s->attr&0x800)?7:0;
      for(int x=left;x<right;)
        {
          unsigned dx=x-s->x,col=dx>>3;
          if(flip)col=s->cols-1-col;
          unsigned id=(s->attr+col*s->rows+(sy>>3))&2047;
          if(id>=bytes/32)return 0;
          const uint8_t *row=patterns+32*id+4*(sy&7);
          int end=x+8-(int)(dx&7);
          if(end>right)end=right;
          for(;x<end;x++,dx++)
            {
              if(dst[x]&mask)continue;
              unsigned tx=(dx&7)^flip;
              unsigned px=(row[tx>>1]>>((tx&1)?0:4))&15;
              if(px)dst[x]=color|px;
            }
        }
    }
  for(unsigned x=0;x<320;x++)dst[x]&=63;
  return 1;
}
#endif
