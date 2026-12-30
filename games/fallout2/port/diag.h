#pragma once
#include <stdio.h>
#ifdef __cplusplus
extern "C"
{
#endif
#ifdef __NuttX__
  void ce_prepare (void);
  void ce_report (const char *phase);
  void ce_frame (void);
  void ce_resume_game (void);
#else
#define ce_report(x) puts (x)
#define ce_frame() ((void)0)
#define ce_resume_game() ((void)0)
#endif
#ifdef __cplusplus
}
#endif
