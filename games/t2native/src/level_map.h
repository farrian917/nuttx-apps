#ifndef T2_LEVEL_MAP_H
#define T2_LEVEL_MAP_H
#include <stdint.h>
#include <string.h>

#define MAP_INDEX 0x6cacu
#define MAP_PACKED 0x88878u
struct level_map
{
  uint8_t index[0x6d20-MAP_INDEX];
  uint8_t packed[0x892e8-MAP_PACKED];
  uint8_t blocks[24][512];
};

static unsigned map_be(const uint8_t *s){return s[0]*256u+s[1];}
static unsigned map_crc(const uint8_t *p,unsigned n)
{
  /* RNC CRC16 (0xa001), four bits per lookup. */
  static const uint16_t lut[16]={
    0x0000,0xcc01,0xd801,0x1400,0xf001,0x3c00,0x2800,0xe401,
    0xa001,0x6c00,0x7800,0xb401,0x5000,0x9c01,0x8801,0x4400
  };
  unsigned crc=0;
  while(n--)
    {
      crc^=*p++;
      crc=(crc>>4)^lut[crc&15];
      crc=(crc>>4)^lut[crc&15];
    }
  return crc;
}

/* RNC1 ($DF5E). Little-endian control words are interleaved with
 * literal runs. Do not fetch a new word until a bit is requested. */
struct map_bits {const uint8_t *p,*end;unsigned bits,left,error;};
static unsigned map_take(struct map_bits *r,unsigned n)
{
  if(n>r->left)
    {
      /* Odd-sized streams can omit the last high byte. */
      if(r->p==r->end){r->error=1;return 0;}
      r->bits|=(unsigned)*r->p++<<r->left;r->left+=8;
      if(r->p!=r->end){r->bits|=(unsigned)*r->p++<<r->left;r->left+=8;}
      if(n>r->left){r->error=1;return 0;}
    }
  unsigned v=r->bits&((1u<<n)-1);
  r->bits>>=n;r->left-=n;
  return v;
}

struct map_codes {uint8_t count[16],symbol[16];};
static int map_table(struct map_bits *r,struct map_codes *h)
{
  unsigned n=map_take(r,5),k=0;
  uint8_t length[16];
  if(n>16)return 0;
  memset(h,0,sizeof *h);
  for(unsigned i=0;i<n;i++)length[i]=map_take(r,4);
  for(unsigned len=1;len<=15;len++)
    for(unsigned i=0;i<n;i++)
      if(length[i]==len){h->symbol[k++]=i;h->count[len]++;}
  return !r->error;
}
static unsigned map_value(struct map_bits *r,const struct map_codes *h)
{
  unsigned code=0,base=0;
  for(unsigned len=1;len<=15;len++)
    {
      code=code*2+map_take(r,1);
      if(code<h->count[len])
        {
          unsigned slot=h->symbol[base+code];
          if(slot<2)return slot;
          return (1u<<(slot-1))|map_take(r,slot-1);
        }
      code-=h->count[len];base+=h->count[len];
    }
  r->error=1;return 0;
}

static int level_unpack(const uint8_t *s,unsigned size,uint8_t *out,unsigned capacity)
{
  if(size<18 || memcmp(s,"RNC\1",4) || map_be(s+4) || map_be(s+6)!=capacity ||
     map_be(s+8) || map_be(s+10)!=size-18 || !s[17] ||
     map_crc(s+18,size-18)!=map_be(s+14))return 0;
  struct map_bits r={s+18,s+size,0,0,0};
  struct map_codes h[3];
  if(map_take(&r,2))return 0;
  unsigned used=0;
  for(unsigned chunk=0;chunk<s[17];chunk++)
    {
      for(unsigned i=0;i<3;i++)if(!map_table(&r,&h[i]))return 0;
      unsigned groups=map_take(&r,16);
      if(!groups || groups>capacity/2+1)return 0;
      for(unsigned i=0;i<groups;i++)
        {
          if(i)
            {
              unsigned back=1+map_value(&r,h+1);
              unsigned len=2+map_value(&r,h+2);
              if(r.error || back>used || len>capacity-used)return 0;
              while(len--){out[used]=out[used-back];used++;}
            }
          unsigned n=map_value(&r,h);
          if(r.error || n>capacity-used || n>(unsigned)(r.end-r.p))return 0;
          memcpy(out+used,r.p,n);used+=n;r.p+=n;
        }
    }
  return used==capacity && map_crc(out,capacity)==map_be(s+12);
}

static int map_unpack(const uint8_t *s,unsigned size,uint8_t *out)
{
  return level_unpack(s,size,out,512);
}

static int level_block(struct level_map *m,unsigned i)
{
  if(i>=24)return 0;
  unsigned a=50+map_be(m->packed+2*i),b=50+map_be(m->packed+2*i+2);
  return a<b && b<=sizeof m->packed && map_unpack(m->packed+a,b-a,m->blocks[i]);
}

/* $6E90 / $6F10: two lists of block IDs per area. Shared blank pages
 * use the same immutable data instead of duplicating the RAM slots. */
static const uint8_t *level_page(const struct level_map *m,unsigned area,
                                 unsigned page,unsigned layer)
{
  if(area>=5 || layer>=2)return NULL;
  const uint8_t *d=m->index+area*12;
  if(page>=d[8]*d[9])return NULL;
  unsigned i=60+map_be(d+4+layer*2)+page;
  if(i>=sizeof m->index || m->index[i]>=24)return NULL;
  return m->blocks[m->index[i]];
}
#endif
