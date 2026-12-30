"""Check production move semantics, guard bytes, and aligned bulk transfer budget."""
from pathlib import Path
import subprocess, tempfile
root = Path(__file__).resolve().parents[1]
code = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
static unsigned slow;
static void *oldmove(void *d, const void *s, size_t n)
{
  slow += n;
  return memmove(d,s,n);
}
#define memmove oldmove
#define memcpy oldmove
#if __has_include("ce_copy.h")
#include "ce_copy.h"
#else
#define ce_memmove oldmove
#define ce_memcpy oldmove
#endif
#undef memmove
#undef memcpy
int main(void)
{
  _Alignas(8) unsigned char a[2048], b[2048];
  for (int i=0;i<2048;i++) a[i]=b[i]=(i*73+i/17)&255;
  for(int n=0;n<=640;n+=(n<80?1:7))
    for(int s=0;s<8;s++) for(int d=-35;d<36;d++) {
      int i=64+s,j=i+d;
      memmove(a+j,a+i,n);
      assert(ce_memmove(b+j,b+i,n)==b+j);
      memcpy(a+1100+s,a+j,n);
      assert(ce_memcpy(b+1100+s,b+j,n)==b+1100+s);
      assert(!memcmp(a,b,sizeof(a)));
    }
  slow=0;
  ce_memmove(b+32,b,608);
  ce_memmove(b,b+32,608);
  ce_memcpy(b+1024,b,640);
  printf("libc bytes per aligned scroll pair + blit: %u\n",slow);
  return slow != 0;
}
'''
with tempfile.TemporaryDirectory() as work:
    exe = work + '/copy'
    subprocess.run(['gcc','-O3','-fno-builtin','-fno-tree-loop-distribute-patterns','-fsanitize=address,undefined','-no-pie','-I'+str(root/'port'),'-x','c','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
