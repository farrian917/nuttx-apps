#pragma once
#include <stdbool.h>

/* One shared 68000, VDP and LCD. The active profile is set under the
 * launch guard and remains constant until display cleanup completes. */
struct genesis_profile
{
  const char *name;
  const char *path;
  bool pal;
  bool xbox;
  bool keyboard;
  bool small;
};

extern const struct genesis_profile *genesis_active;
int genesis_launch(const struct genesis_profile *game, int argc, char **argv);
