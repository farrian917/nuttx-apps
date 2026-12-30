/* Host regression: compare the T2GEN scheduler with plain Musashi on
 * the same ROM polling loops. Link with the unmodified upstream core. */
#include <assert.h>
#include <stdio.h>
#include "m68k.h"
#include "genesis_slice.h"

static unsigned char rom[0xb000];
static unsigned value;
static unsigned reads;
unsigned m68k_read_memory_8(unsigned a)
{
  if (a == 0xff03b1 || a == 0xff0223 || a==0xffe007 || a==0xffe2ab) { reads++; return value; }
  return a < sizeof rom ? rom[a] : 0;
}
unsigned m68k_read_memory_16(unsigned a)
{
  return m68k_read_memory_8(a)*256 + m68k_read_memory_8(a+1);
}
unsigned m68k_read_memory_32(unsigned a)
{
  return m68k_read_memory_16(a)*65536 + m68k_read_memory_16(a+2);
}
void m68k_write_memory_8(unsigned a,unsigned v) { (void)a; (void)v; assert(0); }
void m68k_write_memory_16(unsigned a,unsigned v) { m68k_write_memory_8(a,v); }
void m68k_write_memory_32(unsigned a,unsigned v) { m68k_write_memory_8(a,v); }

static void run(unsigned pc,int budget,int fast,unsigned *state)
{
  m68k_set_reg(M68K_REG_PC,pc);
  m68k_set_reg(M68K_REG_SR,0x2700);
  m68k_set_reg(M68K_REG_D0,0);
  m68k_set_reg(M68K_REG_D1,0);
  reads=0;
  state[0]=fast ? t2_execute_slice(budget,31) : m68k_execute(budget);
  for (int r=M68K_REG_D0;r<=M68K_REG_SR;r++)
    state[r+1]=m68k_get_reg(NULL,r);
  state[M68K_REG_SR+2]=m68k_get_reg(NULL,M68K_REG_IR);
}

int main(void)
{
  const unsigned pc[]={0xa12e,0x6120,0xa0e4,0xfda,0xfee};
  const unsigned char code[][8]={{0xb2,0x79,0,255,3,176,103,248},
    {0xb0,0x79,0,255,3,176,103,248},{0x4a,0x79,0,255,2,34,102,248},
    {0xb0,0x78,0xe0,6,0x67,0xfa},{0xb0,0x78,0xe2,0xaa,0x66,0xfa}};
  m68k_init();
  m68k_set_cpu_type(M68K_CPU_TYPE_68000);
  m68k_pulse_reset();
  m68k_execute(1); /* Consume reset cycles before testing instruction budgets. */
  for (unsigned i=0;i<5;i++)
    {
      memcpy(rom+pc[i],code[i],8);
      unsigned end=pc[i]+(i<3?8:6);
      rom[end]=0x60; rom[end+1]=0xfe; /* BRA.S to self on exit */
      assert(t2_wait_valid(rom,sizeof rom,i));
      for (value=0;value<=1;value++)
        for (int n=1;n<=512;n++)
          {
            unsigned ref[M68K_REG_SR+3]={0},got[M68K_REG_SR+3]={0};
            run(pc[i],n,0,ref);
            unsigned full=reads;
            run(pc[i],n,1,got);
            assert(memcmp(ref,got,sizeof ref)==0);
            if (n==488 && full>2) assert(reads<full);
          }
    }
  puts("PASS Musashi registers, flags and cycles for polling and exit");
}
