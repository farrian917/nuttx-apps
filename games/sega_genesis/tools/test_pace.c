/**
 * @file test_pace.c
 * @brief Verify frame deadlines and presentation cadence across rollover.
 */

#include <assert.h>
#include <stdio.h>
#include "genesis_pace.h"

int
main(void)
{
  struct genesis_pace p = { 0 };
  p.deadline = 4294950000ull;
  for (unsigned i = 1; i <= 18000; i++)
    {
      genesis_advance(&p);
      assert(p.deadline == 4294950000ull + (uint64_t)i * 1000000 / 30);
    }
  assert(genesis_draw(1, 2, 3) && !genesis_draw(1, 3, 3));
  assert(!genesis_draw(0, 2, 3) && genesis_draw(0, 3, 3));
  for (unsigned hz = 50; hz <= 60; hz += 10)
    for (unsigned fps = 15; fps <= 30; fps += fps == 15 ? 5 : 10)
      {
        struct genesis_pace q = { 0 };
        genesis_schedule(&q, hz, fps);
        unsigned count = 0;
        for (unsigned f = 0; f < hz * 60; f++)
          {
            int draw = genesis_due(&q);
            if (fps == 30)
              assert(draw == (hz == 50 ? !(f % 5 % 2) : !(f % 2)));
            if (draw)
              count++;
          }
        assert(count == 60 * fps && q.deadline == 60000000);
      }
  struct genesis_pace q = { 0 };
  genesis_schedule(&q, 60, 30);
  for (int i = 0; i < 40; ++i)
    {
      while (!genesis_due(&q)) {}
      genesis_feedback(&q, q.deadline + (i % 5 ? 0 : 5000), 15);
    }
  assert(q.rate == 30);
  for (int i = 0; i < 30; ++i)
    {
      while (!genesis_due(&q)) {}
      genesis_feedback(&q, q.deadline + 4000, 15);
    }
  assert(q.rate == 15);
  for (int i = 0; i < 120; ++i)
    {
      while (!genesis_due(&q)) {}
      genesis_feedback(&q, q.deadline - 24000, 15);
    }
  assert(q.rate == 30);
  genesis_schedule(&q, 50, 30);
  for (int i = 0; i < 50; i++)
    {
      while (!genesis_due(&q)) {}
      genesis_feedback(&q, q.deadline + 10000, 20);
    }
  assert(q.rate == 20);
  puts("PASS PAL/NTSC deadlines, overload, hysteresis and recovery");
}
