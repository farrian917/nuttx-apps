/** @file session_blocks.c
 * @brief Stress the foreground session tracker under ASan and LeakSanitizer.
 */
#include <assert.h>
#include "../port/session.c"
int main(void)
{
  static void *live[90000];
  for (int pass = 0; pass < 2; pass++)
    {
      for (unsigned i = 0; i < 90000; i++)
        {
          live[i] = ce_strdup("test");
          if (!live[i]) { printf("allocation failed at %u\n", i); return 1; }
        }
      for (unsigned i = 0; i < 90000; i++)
        {
          if (i % 3)
            {
              live[i] = ce_realloc(live[i], 32);
              assert(live[i] && !strcmp(live[i], "test"));
            }
          else
            {
              ce_free(live[i]);
            }
          live[i] = NULL;
        }
      assert(count == 60000);
      ce_release_blocks();
      assert(!count);
    }
}
