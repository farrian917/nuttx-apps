/* Host test: use both real launchers, substituting the SD card and CPU.
 * Run tools/test_mount.sh dune2.gen t2.gen from the Genesis directory.
 */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/statfs.h>
#include <linux/magic.h>
#include "genesis_launch.h"
#include "t2gen_render.h"
#include "t2gen_musashi.h"
#include "t2gen_vdp.h"

int dune2_main(int, char **);
int t2gen_main(int, char **);
static char **roms;
static int mounted, attempts, probes, blocked, missing;

int __wrap_statfs(const char *path, struct statfs *st)
{
  assert(!strcmp(path, "/mnt"));
  st->f_type = mounted ? MSDOS_SUPER_MAGIC : PROC_SUPER_MAGIC;
  return 0;
}

int __wrap_mkdir(const char *path, mode_t mode)
{
  assert(!strcmp(path, "/mnt"));
  errno = EEXIST;
  return -1;
}

int __wrap_mount(const char *dev, const char *path, const char *type,
                 unsigned long flags, const void *data)
{
  attempts++;
  if (mounted || blocked)
    {
      errno = ENOTDIR;
      return -1;
    }
  mounted = 1;
  return 0;
}

int __real_open(const char *, int, ...);
int __wrap_open(const char *path, int flags, ...)
{
  assert(mounted && !blocked);
  assert(!strcmp(path, genesis_active->path));
  if (missing)
    {
      errno = ENOENT;
      return -1;
    }
  return __real_open(roms[genesis_active->pal ? 1 : 2], flags);
}

int t2gen_musashi_probe(const uint8_t *rom, size_t len, const char *fb)
{
  probes++;
  return 0;
}
void t2gen_musashi_set_gameplay(int mode) {}
void t2gen_render_set_view(unsigned view) {}
void t2gen_render_close(void) {}
void t2gen_vdp_dump_write_diagnostics(void) {}
void t2gen_vdp_dump_memory(void) {}
int t2gen_render_snapshot(const char *fb) { return 0; }
int t2gen_render_benchmark(const char *fb, unsigned count) { return 0; }

int main(int argc, char **argv)
{
  assert(argc == 3);
  roms = argv;
  assert(dune2_main(1, argv) == 0);
  assert(t2gen_main(1, argv) == 0);
  assert(dune2_main(1, argv) == 0);
  assert(attempts == 1 && probes == 3);
  mounted = 0;
  missing = 1;
  assert(dune2_main(1, argv) != 0);
  missing = 0;
  assert(t2gen_main(1, argv) == 0);
  assert(attempts == 2 && probes == 4);
  mounted = 0;
  blocked = 1;
  assert(t2gen_main(1, argv) != 0);
  assert(attempts == 3 && probes == 4);
  return 0;
}
