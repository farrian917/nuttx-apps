#ifndef T2GEN_SLICE_H
#define T2GEN_SLICE_H
#include "m68k.h"
#include "genesis_wait.h"

/* No device or interrupt updates occur within a scanline slice. Only skip
 * complete, side-effect-free repetitions after Musashi itself executed the
 * validated RAM poll and took the branch. Run any remainder normally. */
static inline int t2_execute_slice(int budget, unsigned mask)
{
  unsigned pc = m68k_get_reg(NULL, M68K_REG_PC);
  unsigned bit = pc == 0xa12e ? 1u : pc == 0x6120 ? 2u : pc == 0xa0e4 ? 4u :
                 pc == 0xfda ? 8u : pc == 0xfee ? 16u : 0u;
  if (!(mask & bit)) return m68k_execute(budget);

  int first = m68k_execute(1);
  if (first <= 0 || first >= budget) return first;
  int used = first;
  if (m68k_get_reg(NULL, M68K_REG_PC) == pc + (bit >= 8u ? 4u : 6u))
    {
      int branch = m68k_execute(1);
      if (branch <= 0) return branch;
      used += branch;
      if (m68k_get_reg(NULL, M68K_REG_PC) == pc)
        used += t2_wait_cycles(budget - used, first, branch);
    }
  if (used >= budget) return used;
  int tail = m68k_execute(budget - used);
  return tail > 0 ? used + tail : tail;
}
#endif
