#pragma once
#include <stdbool.h>
#include <stddef.h>

/* One shared 68000, VDP and LCD. The active profile is set under the
 * launch guard and remains constant until display cleanup completes. */
struct genesis_profile
{
  const char *name;
  bool generic;
  bool pal;
  bool roadrash3;
  bool xbox;
  bool keyboard;
};

struct genesis_resolution
{
  unsigned w, h;
};

extern const struct genesis_resolution *genesis_resolution;
void genesis_cycle_resolution(void);

extern const struct genesis_profile *genesis_active;
enum { GENESIS_RETURN_MENU = 2 };
int genesis_launch(const char *path);
bool genesis_candidate(const char *path);
int genesis_menu(const char *const *names, size_t count, bool start_held);
