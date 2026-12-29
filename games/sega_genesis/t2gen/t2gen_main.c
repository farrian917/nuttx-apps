#include <nuttx/config.h>
#include "genesis_launch.h"

int t2gen_main(int argc, char **argv)
{
  static const struct genesis_profile game =
    {
      .name = "t2gen",
      .path = CONFIG_GAMES_T2GEN_ROM_PATH,
      .pal = false,
#ifdef CONFIG_GAMES_T2GEN_INPUT_XBOX
      .xbox = true,
#endif
#ifdef CONFIG_GAMES_T2GEN_INPUT_KEYBOARD
      .keyboard = true,
#endif
#ifdef CONFIG_GAMES_T2GEN_DISPLAY_800X480
      .small = true,
#endif
    };
  return genesis_launch(&game, argc, argv);
}
