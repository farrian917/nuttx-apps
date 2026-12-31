#include <assert.h>
#include <string.h>
#include <sys/statfs.h>
#include <linux/magic.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
static int mounts, ready, entries;
int
__wrap_mkdir (const char *p, unsigned m)
{
  errno = EEXIST;
  return -1;
}
int
__wrap_statfs (const char *p, struct statfs *s)
{
  s->f_type = ready ? MSDOS_SUPER_MAGIC : 0;
  return 0;
}
int
__wrap_mount (const char *d, const char *t, const char *f, unsigned long flags,
              const void *o)
{
  assert (!strcmp (d, mounts ? "/dev/emmc0" : "/dev/mmcsd0p0"));
  assert (!strcmp (t, mounts ? "/emmc" : "/mnt"));
  mounts++;
  ready = 1;
  return 0;
}
int fallout2_main (int, char **);
int ce_mount_card (void);
int
ce_native_main (int argc, char **argv)
{
  assert (argc == 1);
  entries++;
  assert (fallout2_main (argc, argv) != 0);
  return 0;
}
int
main (void)
{
  char *a[] = { "fallout2", ".", NULL };
  char cwd[512], after[512];
  assert (getcwd (cwd, sizeof cwd));
  assert (fallout2_main (2, a) != 0);
  assert (!entries);
  assert (fallout2_main (2, a) != 0);
  for (int i = 0; i < 2; ++i)
    {
      FILE *f = fopen (i ? "critter.dat" : "master.dat", "wb");
      assert (f);
      fputc (1, f);
      fclose (f);
    }
  assert (!fallout2_main (2, a));
  assert (!fallout2_main (2, a));
  assert (entries == 2);
  assert (getcwd (after, sizeof after) && !strcmp (after, cwd));
  assert (!ce_mount_card ());
  assert (!ce_mount_card ());
  assert (mounts == 1);
  ready = 0;
  a[1] = "/emmc/missing";
  assert (fallout2_main (2, a) != 0);
  assert (fallout2_main (2, a) != 0);
  assert (mounts == 2);
}
