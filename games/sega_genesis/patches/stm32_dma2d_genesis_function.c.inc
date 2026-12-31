/**
 * @file stm32_dma2d_genesis_function.c.inc
 * @brief Copy pairs of indexed pixels through the STM32 DMA2D RGB565 path.
 */

/**
 * @brief Copy pairs of L8 indices as raw RGB565 words.
 *
 * After START, prepare(arg) may fill a separate buffer in the calling
 * task. It must not block, reenter DMA2D or touch the active buffers.
 * The driver retains the mutex until transfer completion or DMA error.
 */
int stm32_dma2d_genesis_pipeline(const void *src, void *dst,
                                 unsigned src_stride, unsigned dst_stride,
                                 unsigned width_bytes, unsigned height,
                                 void (*prepare)(void *), void *arg)
{
  int ret;

  if (!g_initialized || !src || !dst || !height || height > 65535u ||
      !width_bytes || (width_bytes & 1u) || width_bytes > 32766u ||
      (src_stride & 1u) || (dst_stride & 1u) ||
      src_stride < width_bytes || dst_stride < width_bytes ||
      (((uintptr_t)src | (uintptr_t)dst) & 1u))
    {
      return -EINVAL;
    }

  ret = nxmutex_lock(&g_lock);
  if (ret < 0)
    {
      return ret;
    }

  putreg32((uint32_t)(uintptr_t)src, STM32_DMA2D_FGMAR);
  putreg32((uint32_t)(uintptr_t)dst, STM32_DMA2D_OMAR);
  putreg32((src_stride - width_bytes) / 2u, STM32_DMA2D_FGOR);
  putreg32((dst_stride - width_bytes) / 2u, STM32_DMA2D_OOR);
  putreg32(DMA2D_XGPFCCR_CM(DMA2D_PF_RGB565), STM32_DMA2D_FGPFCCR);
  putreg32(DMA2D_OPFCCR_CM(DMA2D_PF_RGB565), STM32_DMA2D_OPFCCR);
  putreg32(DMA2D_NLR_PL(width_bytes / 2u) | DMA2D_NLR_NL(height),
           STM32_DMA2D_NLR);
  stm32_dma2d_control(STM32_DMA2D_CR_MODE_BLIT,
                       STM32_DMA2D_CR_MODE_CLEAR);
  stm32_dma2d_control(DMA2D_CR_START, 0);
  if (prepare != NULL)
    {
      prepare(arg);
    }

  /* An early completion remains posted while prepare runs. */

  ret = nxsem_wait_uninterruptible(g_interrupt.sem);
  if (ret == OK)
    {
      ret = g_interrupt.error;
    }

  nxmutex_unlock(&g_lock);
  return ret;
}

/** @brief Synchronous copy without overlapping CPU work. */
int stm32_dma2d_genesis_copy_l8x2(const void *src, void *dst,
                                  unsigned src_stride, unsigned dst_stride,
                                  unsigned width_bytes, unsigned height)
{
  return stm32_dma2d_genesis_pipeline(src, dst, src_stride, dst_stride,
                                      width_bytes, height, NULL, NULL);
}
