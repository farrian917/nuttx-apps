#include <nuttx/config.h>
#include "genesis_launch.h"

int dune2_main(int argc, char **argv)
{
  static const struct genesis_profile game =
    {
      .name = "dune2",
      .path = CONFIG_GAMES_DUNE2_ROM_PATH,
      .pal = true,
#ifdef CONFIG_GAMES_DUNE2_INPUT_XBOX
      .xbox = true,
#endif
#ifdef CONFIG_GAMES_DUNE2_INPUT_KEYBOARD
      .keyboard = true,
#endif
#ifdef CONFIG_GAMES_DUNE2_DISPLAY_800X480
      .small = true,
#endif
    };
  return genesis_launch(&game, argc, argv);
}
