"""Budget GCC basic-block visits in overlapping horizontal moves at -Os."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ce_copy.h"
extern volatile unsigned visits;
__attribute__((noinline, noclone))
static void shift(unsigned char *dst, const unsigned char *src, size_t width)
{
  ce_memmove(dst, src, width);
}
int main(void)
{
  _Alignas(8) unsigned char row[648], reference[648];
  unsigned worst = 0;
  for (int delta = 4; delta <= 32; delta += 4) {
    for (int reverse = 0; reverse < 2; ++reverse) {
      int d = 4 + (reverse ? delta : 0);
      int s = 4 + (reverse ? 0 : delta);
      for (int i = 0; i < 648; ++i)
        row[i] = reference[i] = i * 73 + i / 17;
      memmove(reference + d, reference + s, 608);
      visits = 0;
      shift(row + d, row + s, 608);
      unsigned count = visits;
      assert(!memcmp(row, reference, sizeof row));
      if (count > worst) worst = count;
    }
  }
  printf("worst block visits per 608-byte move: %u\n", worst);
  return worst > 3 * (608 / 16) + 16;
}
"""
with tempfile.TemporaryDirectory() as work:
    exe = work + '/row'
    hook = Path(work, 'hook.c')
    hook.write_text('volatile unsigned visits; void __sanitizer_cov_trace_pc(void) { ++visits; }')
    subprocess.run(['gcc', '-c', hook, '-o', work+'/hook.o'], check=True)
    subprocess.run(['gcc', work+'/hook.o' , '-Os', '-fno-builtin', '-fsanitize-coverage=trace-pc',
                    '-I'+str(root/'port'), '-x', 'c', '-', '-o', exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True)
