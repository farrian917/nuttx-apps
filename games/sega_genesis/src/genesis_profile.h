/**
 * @file genesis_profile.h
 * @brief Measure disjoint emulator phases with the NuttX cycle counter.
 */
#pragma once
#include <stdint.h>
#include <stdio.h>

enum genesis_phase_id
{
  GP_CPU, GP_VIDEO, GP_RENDER, GP_OUTPUT, GP_WAIT, GP_COUNT
};

#ifdef CONFIG_GAMES_SEGA_GENESIS_PROFILE
#ifndef GENESIS_TICKS
#  include <nuttx/arch.h>
#  define GENESIS_TICKS() ((uint32_t)up_perf_gettime())
#endif

/** Per-session counters shared with the synchronous renderer. */
struct genesis_profile_data
{
  uint64_t cost[GP_COUNT];
  uint32_t last;
  enum genesis_phase_id phase;
};
extern struct genesis_profile_data genesis_metrics;

/** @brief Begin a fresh session without resetting the system DWT. */
static inline void genesis_profile_start(void)
{
  genesis_metrics = (struct genesis_profile_data){ .last = GENESIS_TICKS() };
}

/** @brief Charge the previous interval before switching phase. */
static inline void genesis_phase(enum genesis_phase_id next)
{
  uint32_t now = GENESIS_TICKS();
  genesis_metrics.cost[genesis_metrics.phase] += (uint32_t)(now - genesis_metrics.last);
  genesis_metrics.last = now;
  genesis_metrics.phase = next;
}

/** @brief Report cumulative guest and submission rates, not panel refresh. */
static inline void
genesis_profile_report(uint64_t elapsed_us, unsigned frames, unsigned shown,
                       unsigned target, unsigned hits, uint64_t skipped)
{
  uint64_t total = 0;
  unsigned pct[GP_COUNT];
  if (!elapsed_us)
    return;
  for (unsigned i = 0; i < GP_COUNT; i++)
    total += genesis_metrics.cost[i];
  for (unsigned i = 0; i < GP_COUNT; i++)
    pct[i] = total ? (unsigned)(genesis_metrics.cost[i] * 100 / total) : 0;
  unsigned guest = (unsigned)(frames * 10000000ull / elapsed_us);
  unsigned lcd = (unsigned)(shown * 10000000ull / elapsed_us);
  printf("Genesis perf: guest=%u.%u shown=%u.%u target=%u "
         "cpu=%u%% vdp+io=%u%% render=%u%% output=%u%% wait=%u%% "
         "idle_hits=%u skipped_cycles=%llu\n",
         guest / 10, guest % 10, lcd / 10, lcd % 10, target,
         pct[GP_CPU], pct[GP_VIDEO], pct[GP_RENDER], pct[GP_OUTPUT],
         pct[GP_WAIT], hits, (unsigned long long)skipped);
}
#else
#  define genesis_phase(next) ((void)0)
#  define genesis_profile_start() ((void)0)
#endif
