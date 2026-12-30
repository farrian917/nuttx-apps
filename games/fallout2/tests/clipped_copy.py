"""Budget scalar stores in clipped, equally phased L8 rows; time uninstrumented copies."""
from pathlib import Path
import subprocess
import tempfile

header = (Path(__file__).resolve().parents[1] / 'port/ce_copy.h').read_text()
program = r"""
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <assert.h>
static unsigned long scalar;
#include "ce_copy.h"
static _Alignas(8) unsigned char src[640*96], dst[1024*96];
__attribute__((noinline,noclone)) static void present(int x)
{
  for (int y = 0; y < 96; ++y)
    ce_memcpy(dst + y*1024 + x, src + y*640 + x, 127);
}
int main(void)
{
  for (unsigned i = 0; i < sizeof src; ++i) src[i] = i*73 + i/17;
  for (int x = 1; x <= 3; ++x) {
    memset(dst, 0, sizeof dst);
    present(x);
    for (int y = 0; y < 96; ++y) {
      assert(!memcmp(dst+y*1024+x, src+y*640+x, 127));
      assert(!dst[y*1024+x-1] && !dst[y*1024+x+127]);
    }
  }
#ifdef COUNT
  printf("scalar bytes: %lu / %d\n", scalar, 3*96*127);
  return scalar > 3*96*18;
#else
  clock_t start = clock();
  for (int i = 0; i < 6000; ++i) present(1 + i%3);
  printf("6000 clipped blits: %.3f ms (%u)\n",
         1000.0*(clock()-start)/CLOCKS_PER_SEC, dst[64]);
#endif
}
"""
with tempfile.TemporaryDirectory() as work:
    for count in (False, True):
        code = header
        if count:
            assert '*d++ = *s++;' in code
            code = code.replace('*d++ = *s++;', '++scalar; *d++ = *s++;')
        Path(work, 'ce_copy.h').write_text(code)
        flags = ['-DCOUNT'] if count else []
        subprocess.run(['gcc', '-O2', '-fno-tree-vectorize', '-fno-builtin',
                        '-fno-tree-loop-distribute-patterns', *flags, '-x', 'c', '-', '-o', 'clip'],
                       cwd=work, input=program, text=True, check=True)
        for _ in range(1 if count else 5):
            subprocess.run(['./clip'], cwd=work, check=True)
