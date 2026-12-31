/**
 * @file test_flip.c
 * @brief Model a shared, immediate CLUT and a delayed LTDC page reload.
 */
#include <assert.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdint.h>

static uint32_t regs[64];
static unsigned polls, latched, uploads, paced;
static uint8_t red[2];

static uint32_t *lcd_register(unsigned offset)
{
  if (offset == 0x24 && regs[offset / 4] && ++polls == 4)
    {
      assert(paced == latched + 1);
      if (latched == 1)
        assert(red[0] == 255 && red[1] == 0);
      latched++;
      polls = 0;
      regs[offset / 4] = 0;
    }
  return &regs[offset / 4];
}

#define GENESIS_LCD(off) (*lcd_register(off))
#define GENESIS_BARRIER() ((void)0)
#include "genesis_render.c"

static struct genesis_raster_s raster;
static const struct genesis_resolution native = { 320, 224 };
const struct genesis_resolution *genesis_resolution = &native;
static uint32_t pages[2][320 * 224 / 4];
static uint8_t staging[3 * 320 * 224];

int __wrap_ioctl(int fd, unsigned long op, ...)
{
  va_list args;
  va_start(args, op);
  const struct fb_cmap_s *map = (void *)va_arg(args, unsigned long);
  va_end(args);
  assert(op == FBIOPUT_CMAP && map->len == 2);
  assert(latched == uploads + 1 && !regs[0x24 / 4]);
  memcpy(red, map->red, sizeof(red));
  uploads++;
  return 0;
}

int stm32_dma2d_genesis_copy_l8x2(const void *src, void *dst, unsigned pitch,
                                 unsigned stride, unsigned w, unsigned h)
{
  assert(pitch == w && stride == w);
  memcpy(dst, src, w * h);
  return 0;
}

static void pace(void *arg)
{
  assert(uploads == paced && latched == paced);
  paced++;
}

int main(void)
{
  g_fd = 0;
  g_pi = (struct fb_planeinfo_s){ 320, 8, sizeof(pages[0]), pages[0] };
  g_panel_w = 320;
  g_panel_h = 224;
  g_output = genesis_fit(320, 224, 320, 224);
  applied_mode = &native;
  spare = pages[1];
  original_page = GENESIS_LCD(0xac) = (uintptr_t)pages[0];
  g_dma_enabled = true;
  g_dma_lines = staging;
#ifdef CONFIG_GAMES_SEGA_GENESIS_FAST_RENDER
  genesis_history_init(&g_history, staging, 320 * 224);
#endif
  genesis_vdp_reset(&raster);
  genesis_vdp_write_control(0x8140);
  genesis_vdp_write_control(0x8c01);
  genesis_vdp_write_control(0x8701);
  for (unsigned y = 0; y < 224; y++)
    {
      if (y == 0 || y == 100)
        {
          genesis_vdp_write_control(0xc002);
          genesis_vdp_write_control(0);
          genesis_vdp_write_data(y ? 0xe00 : 0x00e);
        }
      genesis_vdp_set_scanline(y);
    }
  genesis_vdp_set_scanline(224);
  assert(genesis_render_paced(NULL, pace, NULL) == 0);
  assert(uploads == 1 && red[0] == 255 && red[1] == 0);
  raster.cram[raster.bank[0]][1] = 0xe00;
  raster.cram[raster.bank[100]][1] = 0x00e;
  assert(genesis_render_paced(NULL, pace, NULL) == 0);
  assert(uploads == 2 && red[0] == 0 && red[1] == 255);
  assert(genesis_render_paced(NULL, pace, NULL) == 0);
  assert(uploads == 2 && latched == 2 && !polls && regs[0x24 / 4] == 2);
  puts("PASS delayed LTDC palette transition and asynchronous unchanged flip");
}
