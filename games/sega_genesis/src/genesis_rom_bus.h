/**
 * @file genesis_rom_bus.h
 * @brief Buffer immutable cartridge data in SRAM to limit SDRAM contention.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(GENESIS_FAST_DISPATCH) && !defined(REFERENCE)
struct genesis_rom_line
{
  uint32_t tag;
  uint32_t data[4];
};

static struct genesis_rom_line g_rom_lines[512];
#ifdef GENESIS_COUNT_ROM_FILLS
static unsigned g_rom_fills;
#endif
#endif

/** @brief Invalidate on every launch, even if malloc reuses a ROM address. */
static inline void genesis_rom_reset(void)
{
#if defined(GENESIS_FAST_DISPATCH) && !defined(REFERENCE)
  memset(g_rom_lines, 0, sizeof(g_rom_lines));
#ifdef GENESIS_COUNT_ROM_FILLS
  g_rom_fills = 0;
#endif
#endif
}

/**
 * @brief Locate a checked byte range in the current cartridge.
 * @pre The caller has validated the entire range against the bus mapping.
 * Return the original pointer for partial lines, unaligned storage or
 * straddling operands. Never round a fill past the end of the cartridge.
 */
static inline const uint8_t *
genesis_rom_span(const uint8_t *rom, size_t size, uint32_t a, unsigned bytes)
{
#if defined(GENESIS_FAST_DISPATCH) && !defined(REFERENCE)
  uint32_t base = a & ~15u;
  unsigned offset = a & 15u;
  if (offset + bytes <= 16 && size - base >= 16 && !((uintptr_t)rom & 3u))
    {
      struct genesis_rom_line *line = &g_rom_lines[(a >> 4) & 511u];
      if (line->tag != base + 1u)
        {
          typedef uint32_t alias_word __attribute__((may_alias));
          const volatile alias_word *src = (const volatile alias_word *)(rom + base);
          for (unsigned i = 0; i < 4; ++i)
            line->data[i] = src[i];
          line->tag = base + 1u;
#ifdef GENESIS_COUNT_ROM_FILLS
          ++g_rom_fills;
#endif
        }
      return (const uint8_t *)line->data + offset;
    }
#else
  (void)size;
  (void)bytes;
#endif
  return rom + a;
}

/** @brief Read one mapped cartridge byte. */
static inline uint8_t genesis_rom8(const uint8_t *rom, size_t size, uint32_t a)
{
  return *genesis_rom_span(rom, size, a, 1);
}

/** @brief Read a big-endian word without unaligned loads. */
static inline uint16_t genesis_rom16(const uint8_t *rom, size_t size, uint32_t a)
{
  const uint8_t *p = genesis_rom_span(rom, size, a, 2);
  return ((uint16_t)p[0] << 8) | p[1];
}

/** @brief Read a big-endian longword, including two-byte-aligned operands. */
static inline uint32_t genesis_rom32(const uint8_t *rom, size_t size, uint32_t a)
{
  const uint8_t *p = genesis_rom_span(rom, size, a, 4);
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8) | p[3];
}
