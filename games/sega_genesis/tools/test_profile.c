/**
 * @file test_profile.c
 * @brief Verify counter rollover and exclusion of presentation waits.
 */
#include <assert.h>
#include <stdint.h>
#define CONFIG_GAMES_SEGA_GENESIS_PROFILE 1
static uint32_t ticks;
#define GENESIS_TICKS() ticks
#include "genesis_profile.h"
struct genesis_profile_data genesis_metrics;

int main(void)
{
  ticks = UINT32_MAX - 4;
  genesis_profile_start();
  ticks = 5;
  genesis_phase(GP_VIDEO);
  ticks += 4;
  genesis_phase(GP_WAIT);
  ticks += 80;
  genesis_phase(GP_VIDEO);
  ticks += 6;
  genesis_phase(GP_CPU);
  assert(genesis_metrics.cost[GP_CPU] == 10);
  assert(genesis_metrics.cost[GP_VIDEO] == 10);
  assert(genesis_metrics.cost[GP_WAIT] == 80);
  genesis_profile_report(1000000, 60, 30, 30, 1, 200);
  genesis_profile_start();
  assert(!genesis_metrics.cost[GP_CPU]);
}
