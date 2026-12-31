/**
 * @file test_blocks.c
 * @brief Exercise cached execution boundaries independently of the ROM replay.
 */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#define GENESIS_FAST_DISPATCH 1
#define GENESIS_BLOCKS 1
#define GENESIS_COUNT_FETCHES 1
#define GET_CYCLES() cycles
#define USE_CYCLES(n) (cycles -= (int)(n))
static int cycles, branch, visits, reads;
static unsigned REG_PC, REG_PPC, REG_IR, CPU_STOPPED;
static unsigned char CYC_INSTRUCTION[] = {4, 6};
static unsigned image[16];
static unsigned m68k_read_memory_16(unsigned a)
{
  assert(a < sizeof(image) / 2 && !(a & 1));
  reads++;
  return image[a / 2];
}
static void step(void)
{
  assert(REG_PC == REG_PPC + 2 && REG_IR == image[REG_PPC / 2]);
  visits++;
  if (REG_PPC == 2 && branch)
    REG_PC = 24;
}
static void (*m68ki_instruction_jump_table[])(void) = {step, step};
#include "genesis_dispatch.h"

static void run(int budget)
{
  REG_PC = 0;
  visits = 0;
  cycles = budget;
  while (cycles > 0)
    {
      REG_PPC = REG_PC;
      assert(genesis_dispatch_rom());
    }
}

int main(void)
{
  genesis_dispatch_reset(32);
  for (int i = 0; i < 10; i++)
    run(24);
  assert(genesis_block_steps > 0 && reads == 6);
  for (int n = 1; n <= 24; n++)
    {
      run(n);
      assert(visits == (n + 3) / 4 && REG_PC == 2u * visits);
      assert(cycles == n - 4 * visits);
    }
  branch = 1;
  run(12);
  assert(REG_PC == 26 && visits == 3);
  branch = 0;
  image[0] = 1;
  genesis_dispatch_reset(32);
  run(5);
  assert(visits == 1 && cycles == -1);
  REG_PC = 1;
  assert(!genesis_dispatch_rom());
  REG_PC = 32;
  assert(!genesis_dispatch_rom());
  genesis_dispatch_reset(0);
  REG_PC = 0;
  assert(!genesis_dispatch_rom());
  puts("PASS block replay, cycle budgets, branch exit and cartridge change");
}
