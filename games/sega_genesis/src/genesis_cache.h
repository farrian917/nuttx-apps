/**
 * @file genesis_cache.h
 * @brief Map decoded tiles to board-reserved memory or a heap allocation.
 */
#pragma once

#include <nuttx/config.h>
#include <stdint.h>
#include <stdlib.h>

#define GENESIS_TILE_COUNT 2048u
#define GENESIS_TILE_BYTES 64u

/* Host replays without a generated NuttX configuration use the heap. */
#ifndef CONFIG_GAMES_SEGA_GENESIS_CACHE_START
#  define CONFIG_GAMES_SEGA_GENESIS_CACHE_START 0
#endif
#ifndef CONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE
#  define CONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE 131072
#endif

#define GENESIS_CACHE_START CONFIG_GAMES_SEGA_GENESIS_CACHE_START
#define GENESIS_CACHE_BYTES CONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE
#define GENESIS_CACHE_TILES (GENESIS_CACHE_BYTES / GENESIS_TILE_BYTES)

#if GENESIS_CACHE_BYTES < 0 || GENESIS_CACHE_BYTES % GENESIS_TILE_BYTES || \
    GENESIS_CACHE_TILES > GENESIS_TILE_COUNT
#  error "Tile cache size must be 0..131072 bytes in multiples of 64"
#endif
#if GENESIS_CACHE_START % 32 || GENESIS_CACHE_START > UINTPTR_MAX - GENESIS_CACHE_BYTES
#  error "Tile cache start must be 32-byte aligned and the range must fit"
#endif

/** @return Storage for one session, or NULL for direct VRAM decoding. */
static inline uint8_t *genesis_cache_acquire(void)
{
  if (!GENESIS_CACHE_BYTES)
    return NULL;
  if (GENESIS_CACHE_START)
    return (uint8_t *)(uintptr_t)GENESIS_CACHE_START;
  return malloc(GENESIS_CACHE_BYTES);
}

/** @brief Release only storage owned by the heap allocator. */
static inline void genesis_cache_release(uint8_t *buffer)
{
  if (!GENESIS_CACHE_START)
    free(buffer);
}
