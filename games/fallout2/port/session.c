/** @file session.c
 * @brief Reclaim the single foreground engine's C allocations on task exit.
 * Only references inside the private engine object are redirected. OS and
 * libstdc++ allocations retain their normal ownership and destructors.
 */
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#define INITIAL_SLOTS 65536u
static void *initial[INITIAL_SLOTS];
static void **blocks = initial;
static unsigned slots = INITIAL_SLOTS;
static unsigned mask = INITIAL_SLOTS - 1u;
static unsigned count;

static unsigned home(void *ptr)
{
  return ((uint32_t)((uintptr_t)ptr >> 3) * 2654435761u) >> 12 & mask;
}

static void remember(void *ptr)
{
  if (ptr)
    {
      unsigned i = home(ptr);
      while (blocks[i])
        {
          i = (i + 1) & mask;
        }
      blocks[i] = ptr;
      count++;
    }
}

static int forget(void *ptr)
{
  unsigned hole = home(ptr);
  while (blocks[hole] && blocks[hole] != ptr)
    {
      hole = (hole + 1) & mask;
    }
  if (!blocks[hole])
    {
      return 0;
    }

  /* Close the gap without breaking any colliding key's probe sequence. */
  unsigned i = (hole + 1) & mask;
  while (blocks[i])
    {
      unsigned start = home(blocks[i]);
      if (((hole - start) & mask) < ((i - start) & mask))
        {
          blocks[hole] = blocks[i];
          hole = i;
        }
      i = (i + 1) & mask;
    }
  blocks[hole] = NULL;
  count--;
  return 1;
}

void *ce_malloc(size_t size)
{
  /* Large INI dictionaries can coexist with both DAT indexes. Grow
   * before probing becomes expensive, outside the redirected allocator.
   */
  if (count >= slots - slots / 4)
    {
      void **old = blocks;
      unsigned previous = slots;
      void **next = calloc(slots * 2u, sizeof(*next));
      if (!next)
        {
          return NULL;
        }
      slots *= 2u;
      mask = slots - 1u;
      blocks = next;
      count = 0;
      for (unsigned i = 0; i < previous; i++)
        {
          remember(old[i]);
        }
      if (old != initial)
        {
          free(old);
        }
    }
  void *ptr = malloc(size);
  if (!ptr) printf("CE OOM %lu count=%u\n", (unsigned long)size, count);
  remember(ptr);
  return ptr;
}

void ce_free(void *ptr)
{
  if (ptr)
    {
      forget(ptr);
      free(ptr);
    }
}

void *ce_realloc(void *ptr, size_t size)
{
  if (!ptr)
    {
      return ce_malloc(size);
    }
  if (!size)
    {
      ce_free(ptr);
      return NULL;
    }
  int owned = forget(ptr);
  void *next = realloc(ptr, size);
  if (owned)
    {
      remember(next ? next : ptr);
    }
  return next;
}

char *ce_strdup(const char *text)
{
  size_t size = strlen(text) + 1;
  char *copy = ce_malloc(size);
  return copy ? memcpy(copy, text, size) : NULL;
}

void ce_release_blocks(void)
{
  printf("CE cleanup: %u outstanding blocks\n", count);
  for (unsigned i = 0; i < slots; i++)
    {
      if (blocks[i])
        {
          free(blocks[i]);
          blocks[i] = NULL;
        }
    }
  if (blocks != initial)
    {
      free(blocks);
      memset(initial, 0, sizeof(initial));
    }
  blocks = initial;
  slots = INITIAL_SLOTS;
  mask = slots - 1u;
  count = 0;
}
