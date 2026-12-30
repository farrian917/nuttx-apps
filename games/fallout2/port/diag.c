#include <string.h>
#include <stdint.h>
#include <nuttx/config.h>
#include <arch/board/board.h>
#include "diag.h"
_Static_assert(CONFIG_STM32_DMA2D_FB_BASE >= 0xc1c00000
                   && BOARD_SDRAM1_SIZE <= 26 * 1024 * 1024
                   && CONFIG_STM32_LTDC_FB_BASE >= 0xc1c00000,
               "check SDRAM reservations");
extern unsigned char ce_begin[], ce_end[], ce_data[], ce_data_end[], ce_load[];
typedef void (*ce_ctor_t) (void);
extern ce_ctor_t ce_init_start[], ce_init_end[];
/* Only run from the CE NSH task, after FMC and task atexit are ready. */
void
ce_prepare (void)
{
  memcpy (ce_data, ce_load, (uintptr_t)ce_data_end - (uintptr_t)ce_data);
  memset (ce_begin, 0, (uintptr_t)ce_end - (uintptr_t)ce_begin);
  for (ce_ctor_t *p = ce_init_start; p < ce_init_end; ++p)
    if (*p)
      (*p) ();
}
#include <nuttx/arch.h>
#include <nuttx/sched.h>
#include <malloc.h>
#include <unistd.h>
#include <stdio.h>
#include <time.h>
static uint32_t last;
static unsigned count;

/* A modal screen has its own update loop. Do not count open time as
 * one slow world update when the user returns to the game.
 */
void
ce_resume_game (void)
{
  last = 0;
  count = 0;
}
void
ce_report (const char *phase)
{
  struct mallinfo m = mallinfo ();
  printf ("CE %s: heap free=%d largest=%d peak=%d", phase, m.fordblks, m.mxordblk,
          m.usmblks);
#ifdef CONFIG_STACK_COLORATION
  struct tcb_s *t = nxsched_get_tcb (getpid ());
  if (t)
    printf (" stack high=%lu/%lu",
            (unsigned long)up_check_tcbstack (t, t->adj_stack_size),
            (unsigned long)t->adj_stack_size);
#endif
  putchar ('\n');
}
void
ce_frame (void)
{
  struct timespec t;
  if (clock_gettime (CLOCK_MONOTONIC, &t))
    return;
  uint32_t now = (uint32_t)t.tv_sec * 1000u + t.tv_nsec / 1000000;
  if (!last)
    {
      last = now;
      return;
    }
  ++count;
  if (now - last >= 5000)
    {
      printf ("CE game loop: %lu fps, %lu ms/frame\n",
              (unsigned long)count * 1000 / (now - last),
              (unsigned long)(now - last) / count);
      last = now;
      count = 0;
      ce_report ("playing");
    }
}
