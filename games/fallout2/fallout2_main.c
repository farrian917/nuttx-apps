#ifdef __NuttX__
#include <nuttx/config.h>
#include "port/diag.h"
#else
#include <linux/magic.h>
#define ce_report(x) ((void)0)
#endif
#include <sys/mount.h>
#include <sys/statfs.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
int ce_native_main (int argc, char **argv);
static unsigned char busy;
#ifdef __NuttX__
/* Registered first: do not allow reentry while destructors are running. */
static void
release_ce (void)
{
  extern void ce_release_blocks (void);
  ce_release_blocks ();
  __atomic_clear (&busy, __ATOMIC_RELEASE);
}
#endif
static int
ce_mount_volume (const char *device, const char *target)
{
  struct statfs fs;
  if (!statfs (target, &fs) && fs.f_type == MSDOS_SUPER_MAGIC)
    return 0;
  if (mkdir (target, 0755) < 0 && errno != EEXIST)
    return -1;
  if (mount (device, target, "vfat", 0, NULL) < 0)
    {
      int err = errno;
      if (!statfs (target, &fs) && fs.f_type == MSDOS_SUPER_MAGIC)
        return 0;
      errno = err;
      return -1;
    }
  return 0;
}
int
ce_mount_card (void)
{
  return ce_mount_volume ("/dev/mmcsd0p0", "/mnt");
}
int
fallout2_main (int argc, char **argv)
{
  char old[PATH_MAX];
  const char *path = argc == 2 ? argv[1] : CONFIG_GAMES_FALLOUT2_PATH;
  int result = EXIT_FAILURE;
  bool deferred = false;
  if (argc > 2)
    {
      puts ("usage: fallout2 [directory]");
      return EXIT_FAILURE;
    }
  if (__atomic_test_and_set (&busy, __ATOMIC_ACQUIRE))
    {
      puts ("CE already active");
      return EXIT_FAILURE;
    }
  if ((!strncmp (path, "/mnt/", 5) && ce_mount_card () < 0)
      || (!strncmp (path, "/emmc/", 6)
          && ce_mount_volume ("/dev/emmc0", "/emmc") < 0))
    {
      perror ("CE mount");
      goto done;
    }
  if (!getcwd (old, sizeof old) || chdir (path) != 0)
    {
      printf ("CE: cannot open %s; mount the data volume first\n", path);
      goto done;
    }
  const char *files[] = { "master.dat", "critter.dat" };
  for (int i = 0; i < 2; ++i)
    {
      struct stat s;
      if (stat (files[i], &s) < 0 || !S_ISREG (s.st_mode) || s.st_size <= 0
          || access (files[i], R_OK))
        {
          printf ("CE: missing or unreadable %s in %s\n", files[i], path);
          goto restore;
        }
    }
  if ((mkdir ("data", 0755) < 0 && errno != EEXIST)
      || (mkdir ("data/SAVEGAME", 0755) < 0 && errno != EEXIST))
    {
      perror ("CE saves");
      goto restore;
    }
#ifdef __NuttX__
  if (atexit (release_ce) != 0)
    {
      puts ("CE: cannot register cleanup");
      goto restore;
    }
  deferred = true;
  ce_prepare ();
#endif
  printf ("CE directory: %s\n", path);
  ce_report ("archives present");
  char *args[] = { argv[0], NULL };
  result = ce_native_main (1, args);
  ce_report ("returned");
restore:
  if (chdir (old) != 0)
    {
      perror ("restore cwd");
      result = EXIT_FAILURE;
    }
done:
  if (!deferred)
    __atomic_clear (&busy, __ATOMIC_RELEASE);
  return result;
}