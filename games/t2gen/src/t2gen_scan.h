#ifndef T2GEN_SCAN_H
#define T2GEN_SCAN_H
/* CPSR counts from sync, not the top of the visible panel. Require
 * more than 80 lines of lead time for the staged DMA2D rectangle. */
static inline int t2_scan_busy(unsigned line,unsigned first,unsigned height)
{
  return line < first + height && line + 80u >= first;
}
#include <stdint.h>
struct t2_window { uint32_t x,y,addr,pitch,rows; };

/* L8, 1024x600. Keep pitch and use whole 64-byte bursts around H32/H40. */
static inline struct t2_window t2_view(struct t2_window v)
{
  unsigned x=(v.x&0xffffu)+320u, y=(v.y&0xffffu)+188u;
  v.x=((x+383u)<<16)|x;
  v.y=((y+223u)<<16)|y;
  v.addr+=188u*(v.pitch>>16)+320u;
  v.pitch=(v.pitch&0xffff0000u)|387u; /* LTDC length includes three */
  v.rows=224;
  return v;
}
#endif
