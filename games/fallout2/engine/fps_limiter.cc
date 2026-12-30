// MODIFIED: native H743 silent backend. See LICENSE.md.
#include "fps_limiter.h"

#include <SDL.h>

namespace fallout {

FpsLimiter::FpsLimiter(unsigned int fps)
    : _fps(fps)
    , _ticks(0)
{
}

void FpsLimiter::mark()
{
    _ticks = SDL_GetTicks();
}

void FpsLimiter::throttle() const
{
    const Uint32 elapsed=SDL_GetTicks()-_ticks;
    const Uint32 budget=_fps ? 1000u/_fps : 0;
    if(elapsed<budget) SDL_Delay(budget-elapsed);
}

} // namespace fallout
