#ifndef T2GEN_SCALE_H
#define T2GEN_SCALE_H
#include <stdint.h>

struct t2_viewport
{
  unsigned x, y, w, h, pitch;
};

/* Fit the selected rectangle without enlarging it on a larger panel.
 * Pack whole words in SRAM. DMA2D starts on an even byte, so an odd
 * left margin needs one leading black pixel (e.g. 750 on 1024). */
static inline struct t2_viewport t2_fit(unsigned pw, unsigned ph,
                                         unsigned w, unsigned h)
{
  struct t2_viewport v = {0, 0, w, h, 0};
  if (pw < w || ph < h)
    {
      if (pw * h <= ph * w)
        {
          v.w = pw;
          v.h = pw * h / w;
        }
      else
        {
          v.w = ph * w / h;
          v.h = ph;
        }
    }
  v.x = (pw - v.w) / 2;
  v.y = (ph - v.h) / 2;
  v.pitch = (v.w + (v.x & 1u) + 3u) & ~3u;
  return v;
}

static inline unsigned t2_band_rows(unsigned y, unsigned h)
{
  return h - y < 8 ? h - y : 8;
}

/* Exact nearest-neighbour scaling of the whole Genesis image to L8.
 * Keep each band in AXI SRAM for DMA2D. */
static inline void t2_band(uint32_t *dst,const uint8_t *src,unsigned width,
                           unsigned start,unsigned count,struct t2_viewport v)
{
  for (unsigned j=0;j<count;j++)
    {
      unsigned y=(start+j)*224u/v.h;
      uint32_t *row=dst+j*(v.pitch/4);
      /* SDRAM is device-mapped: read each aligned word once, and build
       * duplicate lines entirely in SRAM without calling debug memcpy. */
      if (j && y==(start+j-1)*224u/v.h)
        {
          const uint32_t *prev=row-(v.pitch/4);
          unsigned i=0;
          for (;i+4<=v.pitch/4;i+=4)
            {
              row[i]=prev[i]; row[i+1]=prev[i+1];
              row[i+2]=prev[i+2]; row[i+3]=prev[i+3];
            }
          for (;i<v.pitch/4;i++) row[i]=prev[i];
          continue;
        }
      const volatile uint32_t *words=(const volatile uint32_t *)(src+y*320);
      if (v.w != 1024)
        {
          uint32_t local[80];
          for (unsigned i=0;i<width/4;i++) local[i]=words[i];
          const uint8_t *line=(const uint8_t *)local;
          uint8_t *out=(uint8_t *)row;
          row[0]=row[v.pitch/4-1]=0;
          out+=v.x&1u;
          for (unsigned x=0;x<v.w;x++) out[x]=line[x*width/v.w];
        }
      else if (width==256)
        {
          for (unsigned i=0;i<64;i++)
            {
              uint32_t p=words[i];
              row[4*i]=(p&255u)*0x01010101u;
              row[4*i+1]=((p>>8)&255u)*0x01010101u;
              row[4*i+2]=((p>>16)&255u)*0x01010101u;
              row[4*i+3]=(p>>24)*0x01010101u;
            }
        }
      else
        {
          uint32_t local[80];
          for (unsigned i=0;i<80;i++) local[i]=words[i];
          const uint8_t *line=(const uint8_t *)local;
          /* Five H40 pixels expand to 4,3,3,3,3 samples (little endian). */
          for (unsigned i=0;i<64;i++)
            {
              const uint8_t *p=line+i*5;
              row[4*i]=p[0]*0x01010101u;
              row[4*i+1]=p[1]*0x010101u | (uint32_t)p[2]<<24;
              row[4*i+2]=p[2]*0x0101u | p[3]*0x01010000u;
              row[4*i+3]=p[3] | p[4]*0x01010100u;
            }
        }
    }
}
#endif
