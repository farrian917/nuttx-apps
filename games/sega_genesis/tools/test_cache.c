/**
 * @file test_cache.c
 * @brief Check fixed, heap and uncached rendering using a Linux host mapping.
 */
#include <assert.h>
#include <sys/mman.h>
#include "genesis_render.c"

int main(void)
{
  static struct genesis_vdp_s v;
  const uintptr_t base = CONFIG_GAMES_SEGA_GENESIS_CACHE_START;
  const unsigned bytes = CONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE;
  uint8_t *area = NULL;
  if (base)
    {
      area = mmap((void *)base, 131072, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
      assert(area == (void *)base);
      memset(area, 0xaa, 131072);
    }

  memset(v.vram, 0x73, sizeof(v.vram));
  tile_cache_begin(&v);
  assert((g_tile_cache != NULL) == (bytes != 0));
  if (base && bytes)
    assert(g_tile_cache == area);
  for (unsigned tile = 0; tile < 2048; tile++)
    {
      assert(tile_pixel(&v, tile, 0, 0) == 7);
      assert(tile_pixel(&v, tile, 1, 0) == 3);
    }
  if (area)
    {
      if (bytes)
        assert(area[bytes - 1] == 3);
      for (unsigned i = bytes; i < 131072; ++i)
        assert(area[i] == 0xaa);
      munmap(area, 131072);
    }
  genesis_cache_release(g_tile_cache);
  puts("PASS tile cache bounds and uncached pixels");
}
