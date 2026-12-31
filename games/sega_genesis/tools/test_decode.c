/**
 * @file test_decode.c
 * @brief Bound external table reads when ROM addresses alias one PC slot.
 */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#define GENESIS_FAST_DISPATCH 1
#define USE_CYCLES(n) (cycles -= (n))
static unsigned REG_PC, REG_IR, opcode, lookups, calls;
static int cycles;
static uint8_t costs[65536];
static void (*handlers[65536])(void);
#define CYC_INSTRUCTION (lookups++, costs)
#define m68ki_instruction_jump_table (lookups++, handlers)

static unsigned m68k_read_memory_16(unsigned address)
{
  assert(address == REG_PC);
  return opcode;
}

static void step(void)
{
  assert(REG_IR == opcode);
  calls++;
}

#include "genesis_dispatch.h"

int main(void)
{
  genesis_dispatch_reset(65536);
  handlers[0] = step;
  costs[0] = 4;
  for (unsigned i = 0; i < 64; i++)
    {
      REG_PC = i * 1024;
      assert(genesis_dispatch_rom());
    }
  assert(calls == 64 && cycles == -256);
  printf("External table reads: %u\n", lookups);
  assert(lookups == 2);
  genesis_dispatch_reset(131072);
  for (opcode = 0; opcode <= 65535; opcode++)
    {
      handlers[opcode] = step;
      costs[opcode] = (uint8_t)(opcode ^ (opcode >> 8));
      cycles = costs[opcode];
      REG_PC = opcode * 2;
      assert(genesis_dispatch_rom() && cycles == 0);
      assert(REG_PC == opcode * 2 + 2);
    }
  assert(calls == 65600);
  puts("PASS all opcode tags and costs");
}
