/* Shared Mega Drive ROM loader and Musashi launch guard. */
#include <nuttx/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "genesis_launch.h"
#include "genesis_vdp.h"
#include "genesis_musashi.h"
#include "genesis_render.h"

const struct genesis_profile *genesis_active;

/* Same launcher task owns the menu, input polling and frame presentation. */
static const struct genesis_resolution modes[] =
{
  {320, 240}, {640, 480}, {800, 640}, {1024, 768}, {1024, 600}
};
#if defined(CONFIG_GAMES_SEGA_GENESIS_DISPLAY_320X240)
#  define INITIAL_MODE 0
#elif defined(CONFIG_GAMES_SEGA_GENESIS_DISPLAY_640X480)
#  define INITIAL_MODE 1
#elif defined(CONFIG_GAMES_SEGA_GENESIS_DISPLAY_800X640)
#  define INITIAL_MODE 2
#elif defined(CONFIG_GAMES_SEGA_GENESIS_DISPLAY_1024X768)
#  define INITIAL_MODE 3
#else
#  define INITIAL_MODE 4
#endif
const struct genesis_resolution *genesis_resolution = &modes[INITIAL_MODE];

void genesis_cycle_resolution(void)
{
  size_t next = (size_t)(genesis_resolution - modes) + 1;
  genesis_resolution = &modes[next % (sizeof modes / sizeof modes[0])];
  printf("\nGenesis resolution: %ux%u\n", genesis_resolution->w,
         genesis_resolution->h);
}

#define ROM_MAX (8u * 1024u * 1024u)
static uint32_t be32(const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | p[3];
}
static uint32_t crc32_buf(const uint8_t *p, size_t len)
{
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < len; ++i)
    {
      crc ^= p[i];
      for (unsigned k = 0; k < 8; ++k)
        crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
  return ~crc;
}
/* Inspect only the first sector when listing. Recheck after opening the
 * selection because the removable card can change between the two reads. */
static bool valid_header(const uint8_t *p, size_t len)
{
  uint32_t pc = be32(p + 4);
  return !memcmp(p + 0x100, "SEGA", 4) && !(pc & 1u) && pc < len;
}

static bool read_all(int fd, uint8_t *p, size_t left)
{
  while (left)
    {
      ssize_t n = read(fd, p, left);
      if (n < 0 && errno == EINTR) continue;
      if (n <= 0) return false;
      p += n;
      left -= n;
    }
  return true;
}

static int open_rom(const char *path, size_t *len)
{
  struct stat st;
  int fd = open(path, O_RDONLY);
  if (fd < 0) return -1;
  if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 512 ||
      (uint64_t)st.st_size > ROM_MAX || (st.st_size & 1))
    {
      close(fd);
      return -1;
    }
  *len = st.st_size;
  return fd;
}

bool genesis_candidate(const char *path)
{
  uint8_t header[512];
  size_t len;
  int fd = open_rom(path, &len);
  if (fd < 0) return false;
  bool ok = read_all(fd, header, sizeof header) && valid_header(header, len);
  close(fd);
  return ok;
}

int genesis_launch(const char *path)
{
  struct genesis_profile game = { .name = "Genesis" };
  size_t len;
  int fd = open_rom(path, &len);
  if (fd < 0)
    {
      puts("Genesis: cannot open ROM or invalid file size");
      return 1;
    }
  uint8_t *rom = malloc(len);
  bool ok = rom && read_all(fd, rom, len) && valid_header(rom, len);
  close(fd);
  if (!ok)
    {
      puts(rom ? "Genesis: read error or invalid cartridge header" :
                 "Genesis: insufficient memory for cartridge");
      free(rom);
      return 1;
    }

  uint32_t crc = crc32_buf(rom, len);
  if (len == 1048576 && crc == 0xb58ae71du)
    {
      game.name = "Dune II";
      game.pal = true;
    }
  else if (len == 2097152 && crc == 0x15785956u)
    {
      game.name = "Road Rash 3";
      game.roadrash3 = true;
    }
  else if (len == 1048576 && crc == 0x2f75e896u)
    game.name = "T2";
  else
    {
      const uint8_t *region = rom + 0x1f0;
      game.generic = true;
      game.pal = (memchr(region, 'E', 16) || region[0] == '8') &&
                 !memchr(region, 'U', 16) && !memchr(region, 'J', 16);
      puts("Genesis: generic cartridge, compatibility not verified");
    }
#ifdef CONFIG_GAMES_SEGA_GENESIS_INPUT_KEYBOARD
  game.keyboard = true;
#elif defined(CONFIG_GAMES_SEGA_GENESIS_INPUT_XBOX)
  game.xbox = true;
#endif
  printf("%s: %s CRC32=%08lx\n", game.name, game.pal ? "PAL" : "NTSC",
         (unsigned long)crc);
  genesis_active = &game;
  t2gen_musashi_set_gameplay(1);
  int rc = t2gen_musashi_probe(rom, len, "/dev/fb0");
  t2gen_render_close();
  genesis_active = NULL;
  free(rom);
  return rc;
}
