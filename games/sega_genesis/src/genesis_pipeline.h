/**
 * @file genesis_pipeline.h
 * @brief Stage the next changed LCD band during the current DMA2D transfer.
 */
#pragma once
#include "genesis_scale.h"

/* The single foreground launcher owns both DMA-visible AXI SRAM slots. */
static uint32_t g_dma_band[2][8 * 1024 / 4] __attribute__((aligned(32)));

struct genesis_pipe
{
  const uint8_t *src;
  const uint8_t *old;
  struct genesis_viewport v;
  unsigned width, next, slot, y, rows;
  unsigned sent, reused, bytes;
};

/** @brief Prepare one band in task context; never block or issue DMA here. */
#ifdef GENESIS_HOT
GENESIS_HOT
#endif
static void
genesis_prepare_band(void *arg)
{
  struct genesis_pipe *p = arg;
  p->rows = 0;
  while (p->next < p->v.h)
    {
      unsigned y = p->next;
      unsigned rows = genesis_band_rows(y, p->v.h);
      p->next += rows;
      if (genesis_band_equal(p->src, p->old, p->width, y, rows, p->v.h))
        {
          p->reused++;
          continue;
        }
      p->slot ^= 1u;
      p->y = y;
      p->rows = rows;
      genesis_band(g_dma_band[p->slot], p->src, p->width, y, rows, p->v);
      return;
    }
}

/** @brief Drain each transfer before reusing its slot or publishing the page. */
static int
genesis_pipeline(struct genesis_pipe *p, uint8_t *view, unsigned stride)
{
  genesis_prepare_band(p);
  while (p->rows)
    {
      uint32_t *band = g_dma_band[p->slot];
      unsigned bytes = p->rows * p->v.pitch;
#if defined(CONFIG_ARMV7M_DCACHE) && !defined(CONFIG_ARMV7M_DCACHE_WRITETHROUGH)
      up_clean_dcache((uintptr_t)band, (uintptr_t)band + ((bytes + 31u) & ~31u));
#endif
#ifdef __arm__
      __asm__ volatile ("dsb sy" ::: "memory");
#endif
      int ret = stm32_dma2d_genesis_pipeline(band, view + p->y * stride,
                                            p->v.pitch, stride, p->v.pitch,
                                            p->rows, genesis_prepare_band, p);
      if (ret < 0)
        return ret;
      p->sent++;
      p->bytes += bytes;
    }
  return 0;
}
