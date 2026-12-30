#include <cassert>
#include <initializer_list>
#include <unistd.h>
#include <fcntl.h>
static int pending = -1;
static int testOpen(const char *, int) { int fd = pending; pending = -1; return fd; }
#define open testOpen
#include "io.cc"
#undef open
int
main ()
{
  int f[2];
  assert (!pipe (f));
  fcntl (f[0], F_SETFL, O_NONBLOCK);
  ceInput (-1);
  for (int c : { 'U', 'L' })
    {
      decode (c);
      SDL_Event event{};
      assert (SDL_PollEvent (&event) && event.type == SDL_KEYDOWN);
      assert (event.key.keysym.scancode == (c == 'U' ? SDL_SCANCODE_F6 : SDL_SCANCODE_F7));
      assert (SDL_PollEvent (&event) && event.type == SDL_KEYUP);
    }
  device = f[0];
  SDL_Event e{};
  int x, y;
#ifdef CONFIG_GAMES_FALLOUT2_XBOX
  xbox_controller_buttonstate_s p{};
  p.x = true;
  p.a = true;
  p.stick_left_x = 20000;
  assert (write (f[1], &p, sizeof p) == sizeof p);
  SDL_PumpEvents ();
  assert (SDL_PollEvent (&e) && e.type == SDL_KEYDOWN
          && e.key.keysym.scancode == SDL_SCANCODE_I);
  SDL_Delay (24);
  SDL_PumpEvents ();
  assert (SDL_GetRelativeMouseState (&x, &y) == 1 && x > 0);
  assert (!SDL_PollEvent (&e));
  p = {};
  assert (write (f[1], &p, sizeof p) == sizeof p);
  assert (SDL_PollEvent (&e) && e.type == SDL_KEYUP);
  assert (!SDL_GetRelativeMouseState (&x, &y));
#else
  keyboard_event_s p{ KEYBOARD_SPECPRESS, KEYCODE_F6 };
  assert (write (f[1], &p, sizeof p) == sizeof p);
  assert (SDL_PollEvent (&e) && e.type == SDL_KEYDOWN
          && e.key.keysym.scancode == SDL_SCANCODE_F6);
  p = { KEYBOARD_SPECREL, KEYCODE_F6 };
  assert (write (f[1], &p, sizeof p) == sizeof p);
  assert (SDL_PollEvent (&e) && e.type == SDL_KEYUP);
  p = { KEYBOARD_SPECPRESS, KEYCODE_RIGHT };
  assert (write (f[1], &p, sizeof p) == sizeof p);
  SDL_PumpEvents ();
  SDL_Delay (22);
  SDL_PumpEvents ();
  SDL_GetRelativeMouseState (&x, &y);
  assert (x > 0);
  p = { KEYBOARD_PRESS, 'j' };
  assert (write (f[1], &p, sizeof p) == sizeof p);
  SDL_PumpEvents ();
  assert (SDL_GetRelativeMouseState (&x, &y) == 1);
#endif
  close (f[1]);
  SDL_PumpEvents ();
  assert (device == -1);
  assert (!SDL_GetRelativeMouseState (&x, &y));
  int late[2];
  assert (!pipe(late));
  fcntl(late[0], F_SETFL, O_NONBLOCK);
  ceInput(0);
  pending = late[0];
  SDL_Delay(1050);
  pollDevice();
  assert(device == late[0]);
  close(late[1]);
  ceInput(-1);
}
