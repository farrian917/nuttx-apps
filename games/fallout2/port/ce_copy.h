/** @file ce_copy.h
 * @brief Aligned L8 scanline moves for the CE renderer.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef uint32_t ce_pixel_word __attribute__((__may_alias__));

/* Snapshot all four aligned words before writing: ranges may overlap by
 * just one word. Explicit loads avoid the per-word branch at -Os and
 * group SDRAM reads ahead of write-through stores in either direction.
 */
static inline void ce_move_block(unsigned char *dst, const unsigned char *src)
{
  const ce_pixel_word *in = (const ce_pixel_word *)src;
  ce_pixel_word *out = (ce_pixel_word *)dst;
  ce_pixel_word a = in[0];
  ce_pixel_word b = in[1];
  ce_pixel_word c = in[2];
  ce_pixel_word d = in[3];

  out[0] = a;
  out[1] = b;
  out[2] = c;
  out[3] = d;
}

/** Move n bytes between valid scanlines, including overlapping ones.
 * Return the original destination. Never issue an unaligned word access:
 * Cortex-M7 may fault on multiword transfers at clipped pixel offsets.
 */
static inline void *ce_memmove(void *dst, const void *src, size_t n)
{
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  if (d == s || n == 0)
    {
      return dst;
    }

  if ((uintptr_t)d - (uintptr_t)s < n)
    {
      d += n;
      s += n;
      if ((((uintptr_t)d | (uintptr_t)s) & 3) == 0)
        {
          while (n >= 16)
            {
              d -= 16;
              s -= 16;
              ce_move_block(d, s);
              n -= 16;
            }
        }
      while (n--)
        {
          *--d = *--s;
        }
    }
  else
    {
      /* A clipped window and its LCD destination often share the same
       * pixel offset. Peel only the prefix needed to align both rows.
       */
      if ((((uintptr_t)d ^ (uintptr_t)s) & 3) == 0)
        {
          while (n && ((uintptr_t)d & 3))
            {
              *d++ = *s++;
              --n;
            }
          while (n >= 16)
            {
              ce_move_block(d, s);
              d += 16;
              s += 16;
              n -= 16;
            }
        }
      while (n--)
        {
          *d++ = *s++;
        }
    }
  return dst;
}

/** Copy n bytes between non-overlapping rows; return dst. */
static inline void *ce_memcpy(void *dst, const void *src, size_t n)
{
  return ce_memmove(dst, src, n);
}