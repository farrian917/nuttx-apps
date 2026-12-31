/**
 * @file test_roadrash3.c
 * @brief Check race progression, steering and live viewport changes.
 */

/* Linux: real launcher, 68000, bus, VDP and software compositor.
 * Replace the LCD, clock and console only. No frame or audio files. */
#include <assert.h>
#include <stdarg.h>
#include <nuttx/video/fb.h>
#include <string.h>
#include "genesis_musashi.c"
#include <sys/mount.h>
#include <sys/stat.h>

static unsigned presentations, last_draw, longest_gap;
static bool overload, stationary;
static unsigned road_checks;
static uint64_t usec;
#include "genesis_launch.h"
static unsigned char pixels[600][1024];
static unsigned key, tick, frames, changes, previous;
static char **script;
static int remaining;

static unsigned
signature(const unsigned char *p, size_t n)
{
  unsigned h = 2166136261u;
  for (size_t i = 0; i < n; i++)
    h = (h ^ p[i]) * 16777619u;
  return h;
}

int
__wrap_ioctl(int fd, unsigned long op, ...)
{
  va_list ap;
  va_start(ap, op);
  void *p = (void *)va_arg(ap, unsigned long);
  va_end(ap);
  if (op == FBIOGET_VIDEOINFO)
    *(struct fb_videoinfo_s *)p = (struct fb_videoinfo_s){ 1024, 600 };
  else if (op == FBIOGET_PLANEINFO)
    *(struct fb_planeinfo_s *)p
        = (struct fb_planeinfo_s){ 1024, 8, sizeof pixels, pixels };
  else if (op != FBIOPUT_CMAP)
    return -1;
  return 0;
}

int __real_open(const char *, int, ...);

int
__wrap_open(const char *p, int f, ...)
{
  return __real_open(!strcmp(p, "/dev/fb0") ? "/dev/null" : p, f);
}

int
__wrap_mkdir(const char *path, mode_t mode)
{
  assert(!strcmp(path, "/mnt"));
  return 0;
}

int
__wrap_mount(const char *dev, const char *path, const char *type,
             unsigned long flags, const void *data)
{
  assert(!strcmp(dev, "/dev/mmcsd0p0") && !strcmp(path, "/mnt"));
  return 0;
}

int __real_genesis_render_paced(const char *, void (*)(void *), void *);

int
__wrap_genesis_render_paced(const char *device, void (*ready)(void *), void *arg)
{
  if (overload && tick >= 1510 && tick < 1690)
    usec += 74000; /* Inject render cost, not extra guest cycles. */
  if (tick - last_draw > longest_gap)
    longest_gap = tick - last_draw;
  if (overload && tick > 1950)
    assert(tick - last_draw == 2);
  last_draw = tick;
  presentations++;
  /* Once the track is visible both planes must use road scroll here.
   * A lost H interrupt leaves sky or dashboard scroll over the road. */
  if (tick >= 950)
    {
      const struct genesis_vdp_s *v = genesis_vdp_state();
      unsigned y = stationary ? 125 : 140;
      assert(v->line_vsram[y][0] == 40 && v->line_vsram[y][1] == 40);
      road_checks++;
    }
  int rc = __real_genesis_render_paced(device, ready, arg);
  if (!stationary && tick >= 1050 && tick < 1290 && !((tick - 1050) % 48))
    {
      static const unsigned widths[] = { 320, 640, 750, 800, 1024 };
      static const unsigned heights[] = { 240, 480, 600, 600, 600 };
      unsigned mode = (tick - 1050) / 48;
      unsigned dx = (1024 - widths[mode]) / 2, dy = (600 - heights[mode]) / 2;
      unsigned active = 0;
      for (unsigned y = 0; y < 600; y++)
        for (unsigned x = 0; x < 1024; x++)
          if (x < dx || x >= 1024 - dx || y < dy || y >= 600 - dy)
            assert(!pixels[y][x]);
          else
            active += pixels[y][x] != 0;
      assert(active);
      printf("PASS live switch %ux%u at tick %u\n", widths[mode], heights[mode],
             tick);
    }
  return rc;
}

int
__wrap_usleep(useconds_t delay)
{
  usec += delay;
  return 0;
}

int
__wrap_clock_gettime(clockid_t id, struct timespec *v)
{
  usec += 250;
  *v = (struct timespec){ usec / 1000000, (usec % 1000000) * 1000 };
  return 0;
}

ssize_t __real_read(int, void *, size_t);

ssize_t
__wrap_read(int fd, void *buf, size_t n)
{
  if (fd)
    return __real_read(fd, buf, n);
  *(unsigned char *)buf = key;
  return 1;
}

int
__wrap_poll(struct pollfd *fd, nfds_t n, int timeout)
{
  const struct genesis_vdp_s *v = genesis_vdp_state();
  unsigned h = 2166136261u;
  /* Recover the native pixels from the scaled LCD without changing the
   * pre-scaling race checkpoints. */
  unsigned width = (v->reg[12] & 1u) ? 320 : 256;
  for (unsigned y = 0; y < 224; y++)
    {
      unsigned char row[320] = { 0 };
      for (unsigned x = 0; x < width; x++)
        row[(320 - width) / 2 + x]
            = pixels[(y * 600 + 223) / 224][(x * 1024 + width - 1) / width];
      h = (h ^ signature(row, 320)) * 16777619u;
    }
  changes += h != previous;
  previous = h;
  tick++;
  if (!overload && tick % 20 == 0)
    printf("state %u %x %x %x %x %x %u %u\n", tick,
           m68k_get_reg(NULL, M68K_REG_PC), m68k_get_reg(NULL, M68K_REG_SR),
           signature(g.ram, 65536), signature(v->vram, 65536), h,
           g_pad_reads, v->dma_transfers);
  if (tick % 500 == 0 || tick == frames)
    printf(
        "f%u pc%x pad%u dma%u unm%u changes%u image%08x ram%08x mode%02x:%02x\n",
        tick, m68k_get_reg(NULL, M68K_REG_PC), g_pad_reads, v->dma_transfers,
        g.unmapped, changes, h, signature(g.ram, 65536), v->reg[0], v->reg[1]);
  /* Brazil with Z80 bus handshakes: grid, acceleration, then steering. */
  if (tick == 1000)
    {
      /* Transparent road pixels expose the asphalt backdrop, not sky. */
      assert(pixels[(136 * 600 + 223) / 224][320] == 62);
      /* The first road row must coincide with the perspective scroll. */
      assert(v->line_vsram[79][0] != 40);
      assert(v->line_vsram[80][0] == 40 && v->line_vsram[80][1] == 40);
      assert(h == 0x11179af2u);
    }
  if (!stationary && tick == 1500)
    assert(h == 0x4a1b2ebbu);
  if (tick == 2000)
    {
      assert(h == 0x04d24892u);
      assert(signature(g.ram, 65536) == 0x70290c26u);
    }
  key = 0;
  if (remaining && atoi(*script) == (int)tick)
    {
      key = script[0][strspn(*script, "0123456789")];
      script++;
      remaining--;
    }
  if (!stationary && tick >= 1050 && tick < 1290 && !((tick - 1050) % 48))
    key = 'r';
  if (tick == frames)
    key = 'q';
  fd->revents = key ? POLLIN : 0;
  return key != 0;
}

int
main(int argc, char **argv)
{
  assert(argc >= 3);
  stationary = getenv("GENESIS_STATIONARY") != NULL;
  overload = getenv("GENESIS_OVERLOAD") != NULL;
  frames = atoi(argv[2]);
  script = argv + 3;
  remaining = argc - 3;
  m68ki_instruction_jump_table
      = calloc(65536, sizeof(*m68ki_instruction_jump_table));
  m68ki_cycles = calloc(m68ki_cycle_rows, sizeof(*m68ki_cycles));
  assert(m68ki_instruction_jump_table && m68ki_cycles);
  int result = genesis_launch(argv[1]);
  if (result)
    return result;
  assert(!g.unmapped);
  printf("PASS road raster: %u checks\n", road_checks);
  if (stationary)
    assert(road_checks == 375);
  else if (!overload)
    assert(road_checks == 525);
#ifdef GENESIS_COUNT_FETCHES
  extern unsigned genesis_fetch_hits, genesis_fetch_misses;
  printf("ROM dispatch hits=%u misses=%u\n", genesis_fetch_hits,
         genesis_fetch_misses);
  assert(genesis_fetch_hits > genesis_fetch_misses);
  extern unsigned genesis_decode_misses;
  printf("External opcode table pairs=%u\n", genesis_decode_misses);
  assert(genesis_decode_misses < genesis_fetch_misses);
#  ifdef GENESIS_BLOCKS
  extern unsigned genesis_block_steps;
  printf("Cached successor instructions=%u\n", genesis_block_steps);
  assert(genesis_block_steps > 100000);
#  endif
#endif
  if (overload)
    {
      assert(longest_gap == 4 && presentations < frames / 2);
      puts("PASS overload: reduced output and recovered at full guest cadence");
    }
  else
    assert(presentations == frames / 2);
  assert(tick == frames && g_pad_reads && changes > 10
         && !genesis_vdp_state()->dma_unsupported);
  return 0;
}
