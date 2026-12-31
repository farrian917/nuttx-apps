/**
 * @file test_dune2.c
 * @brief Replay a PAL mission and check cursor movement and CPU state.
 */

/* Linux: real launcher, 68000, bus, VDP and software compositor.
 * Replace the LCD, clock and console only. No frame or audio files. */
#include <assert.h>
#include <stdarg.h>
#include <nuttx/video/fb.h>
#ifndef REFERENCE
#  define CONFIG_GAMES_SEGA_GENESIS_IDLE 1
#endif
#define CONFIG_GAMES_SEGA_GENESIS_ADAPTIVE 1
#include "genesis_musashi.c"
#include <sys/mount.h>
#include <sys/stat.h>

static unsigned before_x, after_x, presentations;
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
  presentations++;
  return __real_genesis_render_paced(device, ready, arg);
}

static uint64_t usec;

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
  for (unsigned y = 188; y < 412; y++)
    h = (h ^ signature(&pixels[y][352], 320)) * 16777619u;
  changes += h != previous;
  previous = h;
  tick++;
  if (tick == 4600 || tick == 4800 || tick == 5000)
    {
      /* Third SAT entry: linked cursor halves in this mission. */
      unsigned a = ((v->reg[5] & 126) << 9) + 16;
      assert(v->vram[a + 4] == 0xe7 && v->vram[a + 5] == 0xbc);
      unsigned x = (v->vram[a + 6] * 256 + v->vram[a + 7]) & 511;
      if (tick == 4600)
        before_x = x;
      if (tick == 4800)
        after_x = x;
      if (tick == 5000)
        {
          assert(after_x > before_x && x == after_x);
          assert(!memcmp(g.ram + 0xc5b0, "BUILD.EMC", 9));
          printf("mission cursor x=%u -> %u, stopped at %u\n", before_x - 128,
                 after_x - 128, x - 128);
        }
    }
  if (tick % 500 == 0 || tick == frames)
    printf(
        "f%u pc%x pad%u dma%u unm%u changes%u image%08x ram%08x mode%02x:%02x\n",
        tick, m68k_get_reg(NULL, M68K_REG_PC), g_pad_reads, v->dma_transfers,
        g.unmapped, changes, h, signature(g.ram, 65536), v->reg[0], v->reg[1]);
  key = 0;
  if (remaining && atoi(*script) == (int)tick)
    {
      key = script[0][strspn(*script, "0123456789")];
      script++;
      remaining--;
    }
  if (tick == frames)
    key = 'q';
  fd->revents = key ? POLLIN : 0;
  return key != 0;
}

int
main(int argc, char **argv)
{
  assert(argc >= 3);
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
  assert(presentations == frames * 3 / 5 && !g.unmapped);
  assert(tick == frames && g_pad_reads && changes > 10
         && !genesis_vdp_state()->dma_unsupported);
  return 0;
}
