#include <assert.h>
#include <stdio.h>
#include "genesis_pace.h"
int main(void)
{
  struct t2_pace p={0};
  p.deadline=4294950000ull;
  for(unsigned i=1;i<=18000;i++) {
    t2_advance(&p);
    assert(p.deadline==4294950000ull+(uint64_t)i*1000000/30);
  }
  assert(t2_draw(1,2,3) && !t2_draw(1,3,3));
  assert(!t2_draw(0,2,3) && t2_draw(0,3,3));
  puts("PASS 10 minutes, timer rollover and render divider");
}
