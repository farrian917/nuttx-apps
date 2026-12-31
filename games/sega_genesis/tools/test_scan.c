/**
 * @file test_scan.c
 * @brief Check scanout safety at frame boundaries and during active lines.
 */

#include <assert.h>
#include <stdio.h>
#include "genesis_scan.h"

int
main(void)
{
  struct genesis_window original
      = { 0x04a000a1, 0x026f0018, 0xc1cb5000, 0x04000403, 600 };
  struct genesis_window view = genesis_view(original);
  assert(view.x == 0x036001e1 && view.y == 0x01b300d4);
  assert(view.addr == 0xc1ce4140 && view.pitch == 0x04000183
         && view.rows == 224);
  for (unsigned width = 256; width <= 320; width += 64)
    for (unsigned row = 0; row < 224; row++)
      assert(view.addr + row * (view.pitch >> 16) + (384 - width) / 2
             == original.addr + (188 + row) * 1024 + (1024 - width) / 2);
  /* Measured LTDC: 636 lines, layer begins at 24; centered 224 rows. */
  for (unsigned line = 0; line < 636; line++)
    {
      unsigned next = line, wait = 0;
      while (genesis_scan_busy(next, 212, 224))
        {
          next = (next + 1) % 636;
          assert(++wait <= 304);
        }
      for (unsigned dt = 0; dt <= 80; dt++)
        {
          unsigned y = (next + dt) % 636;
          if (y >= 212 && y < 436)
            {
              printf("FAIL start=%u overlap=%u\n", line, y);
              return 1;
            }
        }
      if (line >= 436 || line < 132)
        assert(!wait);
    }
  puts("PASS all 636 start lines, including wrap and 80-line transfer margin");
}
