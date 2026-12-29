#ifndef T2GEN_SCALE_H
#define T2GEN_SCALE_H
#include <stdint.h>

/* Exact nearest-neighbour scaling of the whole Genesis image to L8.
 * Keep each band in AXI SRAM for DMA2D. */
static inline void t2_band(uint32_t *dst,const uint8_t *src,unsigned width,
                           unsigned start,unsigned count,unsigned out_w,unsigned out_h)
{
  for (unsigned j=0;j<count;j++)
    {
      unsigned y=(start+j)*224u/out_h;
      uint32_t *row=dst+j*(out_w/4);
      /* SDRAM is device-mapped: read each aligned word once, and build
       * duplicate lines entirely in SRAM without calling debug memcpy. */
      if (j && y==(start+j-1)*224u/out_h)
        {
          const uint32_t *prev=row-(out_w/4);
          for (unsigned i=0;i<(out_w/4);i+=4)
            {
              row[i]=prev[i]; row[i+1]=prev[i+1];
              row[i+2]=prev[i+2]; row[i+3]=prev[i+3];
            }
          continue;
        }
      const volatile uint32_t *words=(const volatile uint32_t *)(src+y*320);
      if (out_w == 800)
        {
          uint32_t local[80];
          for (unsigned i=0;i<width/4;i++) local[i]=words[i];
          const uint8_t *line=(const uint8_t *)local;
          uint8_t *out=(uint8_t *)row;
          for (unsigned x=0;x<out_w;x++) out[x]=line[x*width/out_w];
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
