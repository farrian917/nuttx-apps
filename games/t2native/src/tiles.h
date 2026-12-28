#ifndef T2_TILES_H
#define T2_TILES_H
#include "level_map.h"

/* $6922: bank lengths include one byte beyond the complete tiles. */
static const unsigned tile_addr[]={0x892e8,0x8b30a};
static const unsigned tile_size[]={8226,4953};
struct tile_bank
{
  uint8_t pixels[0x9800];
  uint8_t red[256],green[256],blue[256];
  unsigned bytes;
};
static int tile_decode(struct tile_bank *t,const uint8_t *src,unsigned bank)
{
  if(bank>1)return 0;
  t->bytes=bank?0x2e00:0x4c00;
  if(!level_unpack(src,tile_size[bank],t->pixels,t->bytes+1))return 0;
  /* Expand backwards in place, keeping unread pairs intact. */
  for(unsigned j=t->bytes;j--;)
    {
      unsigned pair=t->pixels[j];
      t->pixels[j*2]=pair>>4;
      t->pixels[j*2+1]=pair&15;
    }
  return 1;
}

/* $6ECA / $B884: level colours occupy CRAM lines two and three. */
static void tile_palette(struct tile_bank *t,const uint8_t *src)
{
  memset(t->red,0,256);memset(t->green,0,256);memset(t->blue,0,256);
  for(unsigned j=32;j<64;j++,src+=2)
    {
      unsigned c=map_be(src);
      t->red[j]=((c>>1)&7)*255/7;
      t->green[j]=((c>>5)&7)*255/7;
      t->blue[j]=((c>>9)&7)*255/7;
    }
}

/* $678C, delta tables $BB7A / $BB9A. Tile rows are 16 patterns apart. */
static uint16_t tile_word(unsigned cell,unsigned layer,unsigned x,unsigned y)
{
  return cell+(layer<<15)+(x^!(cell&0x800))+16*(y^!!(cell&0x1000));
}
/* Resolve the two pattern addresses once per clipped 8x8 tile. */
static int tile_rect(const struct level_map *m,const struct tile_bank *t,
                     unsigned area,unsigned cx,unsigned cy,uint8_t *dst,
                     unsigned right,unsigned bottom,unsigned tag)
{
  static const uint8_t blank[64]={0};
  for(unsigned x=0;x<right;)
    {
      unsigned wx=cx+x,lo=wx&7,width=8-lo;
      if(width>right-x)width=right-x;
      const uint8_t *a=level_page(m,area,wx>>8,0);
      const uint8_t *b=level_page(m,area,wx>>8,1);
      if(!a || !b)return 0;
      for(unsigned y=0;y<bottom;)
        {
          unsigned wy=cy+y,height=8-(wy&7);
          if(height>bottom-y)height=bottom-y;
          unsigned cell=2*((wy>>4)*16+((wx>>4)&15));
          unsigned u=tile_word(map_be(a+cell),0,(wx>>3)&1,(wy>>3)&1);
          unsigned v=tile_word(map_be(b+cell),1,(wx>>3)&1,(wy>>3)&1);
          if((v&0x8000) && !(u&0x8000)){unsigned swap=u;u=v;v=swap;}
          const uint8_t *front=(u&2047)<t->bytes/32?t->pixels+64*(u&2047):blank;
          const uint8_t *back=(v&2047)<t->bytes/32?t->pixels+64*(v&2047):blank;
          unsigned flip_u=((u&0x800)?7:0)|((u&0x1000)?56:0);
          unsigned flip_v=((v&0x800)?7:0)|((v&0x1000)?56:0);
          unsigned pal_u=(u>>9)&48,pal_v=(v>>9)&48;
          /* Preserve occlusion in the ring only, not the flat palette view. */
          pal_u|=(u>>8)&tag;pal_v|=(v>>8)&tag;
          for(unsigned dy=0;dy<height;dy++)
            {
              uint8_t *row=dst+320*(y+dy)+x;
              unsigned start=8*((wy&7)+dy)+lo;
              for(unsigned dx=0;dx<width;dx++)
                {
                  unsigned pos=start+dx;
                  unsigned f=front[pos^flip_u],bpx=back[pos^flip_v];
                  row[dx]=f?(f|pal_u):bpx?(bpx|pal_v):0;
                }
            }
          y+=height;
        }
      x+=width;
    }
  return 1;
}

static int tile_bounds(const struct level_map *m,unsigned area,unsigned cx,unsigned cy)
{
  return area<5 && cy<=32 && cx+320u>=cx && cx+320u<=256u*m->index[area*12+9];
}

static inline int tile_view(const struct level_map *m,const struct tile_bank *t,
                     unsigned area,unsigned cx,unsigned cy,uint8_t *dst)
{
  return tile_bounds(m,area,cx,cy) && tile_rect(m,t,area,cx,cy,dst,320,224,0);
}

/* The caller owns a persistent background buffer, not the sprite overlay.
 * Zero-init the cache and clear valid after in-place map or bank changes. */
struct tile_cache
{
  const struct level_map *map;
  const struct tile_bank *bank;
  uint8_t *pixels;
  unsigned area,x,y,valid,width;
};

/* Store world pixel (x,y) at (x % 320,y % 224). Each rectangle
 * crosses at most one seam on each axis. tile_rect keeps pitch 320. */
static int tile_ring_rect(const struct level_map *m,const struct tile_bank *t,
                          unsigned area,unsigned x,unsigned y,uint8_t *dst,
                          unsigned width,unsigned height)
{
  unsigned top=y%224;
  while(height)
    {
      unsigned h=224-top;
      if(h>height)h=height;
      unsigned left=x%320;
      unsigned w=320-left;
      if(w>width)w=width;
      uint8_t *row=dst+320*top;
      if(!tile_rect(m,t,area,x,y,row+left,w,h,128))return 0;
      if(w<width && !tile_rect(m,t,area,x+w,y,row,width-w,h,128))return 0;
      y+=h; height-=h; top=0;
    }
  return 1;
}

/* A logical scanline consists of first[0..length) followed by
 * second[0..320-length). Bit 7 is BG priority; bits 0..5 are color. No temporary linear frame is required. */
struct tile_row
{
  const uint8_t *first,*second;
  unsigned length;
};
static inline struct tile_row tile_scanline(const struct tile_cache *c,unsigned y)
{
  if(!c->valid || y>=224)return (struct tile_row){0};
  const uint8_t *row=c->pixels+320*((c->y+y)%224);
  unsigned left=c->x%320;
  return (struct tile_row){row+left,row,320-left};
}

/* Return newly composed pixels (not bytes moved), or -1 on failure. */
static inline int tile_scroll_width(struct tile_cache *c,const struct level_map *m,
                              const struct tile_bank *t,unsigned area,
                              unsigned cx,unsigned cy,uint8_t *dst,unsigned width)
{
  if(area>=5 || cy>32 || (width!=256 && width!=320) ||
     cx+width<cx || cx+width>256u*m->index[area*12+9]){c->valid=0;return -1;}
  int reuse=c->valid && c->width==width && c->map==m && c->bank==t && c->area==area && c->pixels==dst;
  int dx=reuse?(int)cx-(int)c->x:320;
  int dy=reuse?(int)cy-(int)c->y:0;
  if(!dx && !dy)return 0;
  c->valid=0;
  unsigned composed=width*224;
  if(dx>=(int)width || dx<=-(int)width)
    {
      if(!tile_ring_rect(m,t,area,cx,cy,dst,width,224))return -1;
    }
  else
    {
      unsigned w=dx<0?-dx:dx,h=dy<0?-dy:dy;
      /* Draw the full horizontal strip, excluding its corner from
       * the vertical strip. All overlapping pixels stay in place. */
      unsigned row=dy>0?224-h:0;
      if(h && !tile_ring_rect(m,t,area,cx,cy+row,dst,width,h))return -1;
      unsigned col=dx>0?width-w:0;
      row=dy<0?h:0;
      if(w && !tile_ring_rect(m,t,area,cx+col,cy+row,dst,w,224-h))return -1;
      composed=width*h+w*(224-h);
    }
  *c=(struct tile_cache){m,t,dst,area,cx,cy,1,width};
  return (int)composed;
}
static inline int tile_scroll(struct tile_cache *c,const struct level_map *m,
                              const struct tile_bank *t,unsigned area,
                              unsigned cx,unsigned cy,uint8_t *dst)
{
  return tile_scroll_width(c,m,t,area,cx,cy,dst,320);
}
#endif
