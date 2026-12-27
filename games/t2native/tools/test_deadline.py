"""Exercise the production 60 Hz deadline update across diagnostic wrap."""
from pathlib import Path
import subprocess
import tempfile

src = (Path(__file__).resolve().parents[1] / 'src/main.c').read_text()
init = src.index('unsigned ticks=0')
step = src.index('ticks++;', init)
code = r'''
#include <stdint.h>
#include <stdio.h>
static uint64_t monotonic_ns(void) { return 123456789; }
int main(void) {
''' + src[init:src.index('for(;;)', init)] + r'''
  /* Start on a whole second so the fractional remainder is zero. */
  uint64_t n = UINT32_MAX / 60 * 60;
  ticks = n;
  next = start + n / 60 * 1000000000ull;
  for (int i = 0; i < 120; ++i) {
''' + src[step:src.index('}\n      while(next<=begin)', step)] + r'''
    if (next != start + ++n * 1000000000ull / 60) {
      fprintf(stderr, "wrong deadline at tick %llu (counter %u)\n",
              (unsigned long long)n, ticks);
      return 1;
    }
  }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'deadline'
    subprocess.run(['cc', '-std=c99', '-x', 'c', '-', '-o', exe],
                   input=code, text=True, check=True)
    subprocess.run([exe], check=True)
