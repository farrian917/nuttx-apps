/* Real directory scan and loader; substitute the mount, menu and CPU. */
#include <stdio.h>
#include <dirent.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/statfs.h>
#include <linux/magic.h>
#include "genesis_launch.h"
#include "genesis_render.h"
#include "genesis_musashi.h"
#include "genesis_vdp.h"

int sega_main(int, char **);
static int mounted, attempts, probes, blocked, picks;
static const char *folder;
DIR *__real_opendir(const char *);
DIR *__wrap_opendir(const char *path)
{
  assert(mounted && !strcmp(path,"/mnt/sega"));
  return __real_opendir(folder);
}
int genesis_menu(const char *const *names, size_t count, bool start_held)
{
  static const char *expected[]={"a Dune.MD","B.gen","c.BIN","demo.gen"};
  if(probes==5) { assert(start_held); return -1; }
  assert(count==4);
  for(int i=0;i<4;i++) assert(!strcmp(names[i],expected[i]));
  return picks<4 ? picks++ : -1;
}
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

int __real_open(const char *,int,...);
int __wrap_open(const char *p,int flags,...)
{
  char file[512];
  assert(!strncmp(p,"/mnt/sega/",10));
  snprintf(file,sizeof file,"%s/%s",folder,p+10);
  return __real_open(file,flags);
}
int t2gen_musashi_probe(const uint8_t *rom,size_t len,const char *fb)
{
  if(probes==4) { probes++; return GENESIS_RETURN_MENU; }
  assert(genesis_active->pal==(probes==0));
  assert(genesis_active->roadrash3==(probes==2));
  assert(genesis_active->generic==(probes==3));
  assert(sega_main(1,NULL)==-EBUSY);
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

int main(int argc,char **argv)
{
  folder=argv[1];
  assert(sega_main(1,argv)==0 && probes==4 && attempts==1);
  char *missing[]={"sega","/mnt/sega/missing.gen"};
  assert(sega_main(2,missing)!=0 && attempts==1);
  assert(sega_main(1,argv)==0 && probes==4 && attempts==1);
  char *direct[]={"sega","/mnt/sega/B.gen"};
  assert(sega_main(2,direct)==0 && probes==5);
  mounted=0; blocked=1;
  assert(sega_main(1,argv)!=0 && attempts==2);
  return 0;
}
