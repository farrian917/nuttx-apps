#ifndef T2GEN_WAIT_H
#define T2GEN_WAIT_H
#include <string.h>
#include <stdint.h>
extern unsigned t2_wait_mask;
static inline int t2_wait_valid(const uint8_t *rom,size_t size,unsigned i)
{
  static const unsigned pc[]={0xa12e,0x6120,0xa0e4};
  static const uint8_t code[][8]={
    {0xb2,0x79,0,0xff,3,0xb0,0x67,0xf8},
    {0xb0,0x79,0,0xff,3,0xb0,0x67,0xf8},
    {0x4a,0x79,0,0xff,2,0x22,0x66,0xf8}};
  return i<3 && size>=pc[i]+8 && !memcmp(rom+pc[i],code[i],8);
}
static inline int t2_wait_cycles(int left,int first,int branch)
{
  int pair=first+branch;
  return pair>0 && left>=pair ? left-left%pair : 0;
}
#endif
