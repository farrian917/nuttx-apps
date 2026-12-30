#include <SDL.h>
#include <time.h>
#include <errno.h>
#include <poll.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <stdlib.h>
#ifdef __NuttX__
#include <nuttx/config.h>
#endif
#ifdef CONFIG_GAMES_FALLOUT2_XBOX
#include <nuttx/input/xbox-controller.h>
#elif defined(CONFIG_GAMES_FALLOUT2_KEYBOARD)
#include <nuttx/input/keyboard.h>
#endif
namespace
{
struct Input
{
  int fd, dx, dy;
  unsigned buttons, head, count;
  bool text, relative;
  Uint8 keys[SDL_NUM_SCANCODES];
  SDL_Event queue[32];
};
Input in;
struct Timer
{
  int id;
  Uint32 due, period;
  Uint32 (*call) (Uint32, void *);
  void *arg;
};
Timer timer;
unsigned serial;
void
service ()
{
  if (!timer.call || int32_t (SDL_GetTicks () - timer.due) < 0)
    return;
  auto cb = timer.call;
  int id = timer.id;
  timer.call = nullptr;
  auto period = cb (timer.period, timer.arg);
  if (id == timer.id && period)
    timer = { id, SDL_GetTicks () + period, period, cb, timer.arg };
}
int
asciiCode (unsigned char c)
{
  int k = 0;
  if (c >= 'A' && c <= 'Z')
    c += 'a' - 'A';
  if (c >= 'a' && c <= 'z')
    k = SDL_SCANCODE_A + c - 'a';
  else if (c >= '1' && c <= '9')
    k = SDL_SCANCODE_1 + c - '1';
  else
    switch (c)
      {
      case '0':
        k = SDL_SCANCODE_0;
        break;
      case 10:
      case 13:
        k = SDL_SCANCODE_RETURN;
        break;
      case 27:
        k = SDL_SCANCODE_ESCAPE;
        break;
      case 8:
      case 127:
        k = SDL_SCANCODE_BACKSPACE;
        break;
      case 9:
        k = SDL_SCANCODE_TAB;
        break;
      case 32:
        k = SDL_SCANCODE_SPACE;
        break;
      case '.':
        k = SDL_SCANCODE_PERIOD;
        break;
      case ',':
        k = SDL_SCANCODE_COMMA;
        break;
      default:
        return 0;
      }
  return k;
}
void
decode (unsigned char c)
{
  if (!in.text)
    {
      switch (c)
        {
        case 'W':
          in.dy -= 12;
          return;
        case 'S':
          in.dy += 12;
          return;
        case 'A':
          in.dx -= 12;
          return;
        case 'D':
          in.dx += 12;
          return;
        case 'J':
          in.buttons = 1;
          return;
        case 'K':
          in.buttons = 4;
          return;
        }
    }
  int k = !in.text && c == 'U' ? SDL_SCANCODE_F6
          : !in.text && c == 'L' ? SDL_SCANCODE_F7
                                 : asciiCode (c);
  if (!k)
    return;
  SDL_Event e{};
  e.key.keysym.scancode = (SDL_Scancode)k;
  e.type = SDL_KEYDOWN;
  SDL_PushEvent (&e);
  e.type = SDL_KEYUP;
  SDL_PushEvent (&e);
}
static int device = -1;
static unsigned held, arrows, edgeMask;
static int vx, vy;
static Uint32 lastMove;
static void
key (int code, bool down)
{
  if (!code)
    return;
  SDL_Event e{};
  e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  e.key.keysym.scancode = (SDL_Scancode)code;
  SDL_PushEvent (&e);
}
static void
disconnect ()
{
  if (device >= 0)
    close (device);
  device = -1;
  held = arrows = edgeMask = 0;
  vx = vy = 0;
  in.dx = in.dy = 0;
  lastMove = SDL_GetTicks ();
}
#ifdef CONFIG_GAMES_FALLOUT2_XBOX
static int
axis (int v)
{
  return abs (v) < 7000 ? 0 : v / 3200;
}
static void
report (const xbox_controller_buttonstate_s &p)
{
  held = (p.a ? 1 : 0) | ((p.b || p.bumper_right) ? 4 : 0);
  vx = axis (p.stick_left_x) + 3 * (p.dpad_right - p.dpad_left);
  vy = -axis (p.stick_left_y) + 3 * (p.dpad_down - p.dpad_up);
  const bool pressed[] = {
    p.x, p.y, p.start, p.back, p.bumper_left, p.stick_click_left, p.stick_click_right
  };
  const int codes[]
      = { SDL_SCANCODE_I,     SDL_SCANCODE_C,  SDL_SCANCODE_ESCAPE, SDL_SCANCODE_P,
          SDL_SCANCODE_SPACE, SDL_SCANCODE_F6, SDL_SCANCODE_F7 };
  for (unsigned i = 0; i < sizeof pressed / sizeof pressed[0]; ++i)
    {
      if (pressed[i] != bool (edgeMask & (1u << i)))
        {
          edgeMask ^= 1u << i;
          key (codes[i], pressed[i]);
        }
    }
}
#elif defined(CONFIG_GAMES_FALLOUT2_KEYBOARD)
static void
report (const keyboard_event_s &e)
{
  unsigned c = e.code;
  bool down = e.type == KEYBOARD_PRESS || e.type == KEYBOARD_SPECPRESS;
  if (e.type == KEYBOARD_SPECPRESS || e.type == KEYBOARD_SPECREL)
    {
      unsigned bit = c == KEYCODE_LEFT    ? 1
                     : c == KEYCODE_RIGHT ? 2
                     : c == KEYCODE_UP    ? 4
                     : c == KEYCODE_DOWN  ? 8
                                          : 0;
      if (bit)
        {
          if (down)
            arrows |= bit;
          else
            arrows &= ~bit;
          vx = 5 * (int (bool (arrows & 2)) - int (bool (arrows & 1)));
          vy = 5 * (int (bool (arrows & 8)) - int (bool (arrows & 4)));
          return;
        }
      if (c >= KEYCODE_F1 && c <= KEYCODE_F12)
        key (SDL_SCANCODE_F1 + c - KEYCODE_F1, down);
      else if (c == KEYCODE_ENTER)
        key (SDL_SCANCODE_RETURN, down);
      return;
    }
  if (e.type != KEYBOARD_PRESS && e.type != KEYBOARD_RELEASE)
    return;
  if (c >= 'A' && c <= 'Z')
    c += 'a' - 'A';
  unsigned btn = c == 'j' ? 1 : c == 'k' ? 4 : 0;
  if (btn && (!in.text || (!down && (held & btn))))
    {
      if (down)
        held |= btn;
      else
        held &= ~btn;
      return;
    }
  if (c < 128)
    key (asciiCode (c), down);
}
#endif
#if defined(CONFIG_GAMES_FALLOUT2_KEYBOARD) || defined(CONFIG_GAMES_FALLOUT2_XBOX)
#ifdef CONFIG_GAMES_FALLOUT2_XBOX
  const char *path = "/dev/xboxa";
#else
  const char *path = "/dev/kbda";
#endif
static Uint32 lastProbe;
#endif
static void
pollDevice ()
{
#if defined(CONFIG_GAMES_FALLOUT2_KEYBOARD) || defined(CONFIG_GAMES_FALLOUT2_XBOX)
  if (device < 0)
    {
      Uint32 now = SDL_GetTicks ();
      if (in.fd < 0 || now - lastProbe < 1000)
        return;
      lastProbe = now;
      device = open (path, O_RDONLY | O_NONBLOCK);
      if (device < 0)
        return;
      printf ("CE: attached %s\n", path);
    }
  for (int i = 0; i < 12 && !in.count; i++)
    {
#ifdef CONFIG_GAMES_FALLOUT2_XBOX
      xbox_controller_buttonstate_s e{};
#else
      keyboard_event_s e{};
#endif
      ssize_t n = read (device, &e, sizeof e);
      if (n < 0 && (errno == EAGAIN || errno == EINTR))
        break;
      if (n != sizeof e)
        {
          disconnect ();
          puts ("CE: USB disconnected, using NSH");
          for (int k = 0; k < SDL_NUM_SCANCODES; k++)
            if (in.keys[k])
              key (k, false);
          return;
        }
      unsigned prev = held;
      report (e);
      if (held != prev)
        break;
    }
  Uint32 now = SDL_GetTicks ();
  if (now - lastMove >= 16)
    {
      in.dx += vx;
      in.dy += vy;
      lastMove = now;
    }
#endif
}
}
void
ceInput (int fd)
{
  disconnect ();
  in = Input{};
  in.fd = fd;
  timer = {};
  if (fd < 0)
    return;
#if defined(CONFIG_GAMES_FALLOUT2_KEYBOARD) || defined(CONFIG_GAMES_FALLOUT2_XBOX)
  device = open (path, O_RDONLY | O_NONBLOCK);
  lastProbe = SDL_GetTicks ();
  printf ("CE: %s\n", device < 0 ? "using NSH" : path);
#endif
}
Uint32
SDL_GetTicks ()
{
  timespec t{};
  clock_gettime (CLOCK_MONOTONIC, &t);
  return Uint32 (t.tv_sec) * 1000u + t.tv_nsec / 1000000;
}
void
SDL_Delay (Uint32 ms)
{
  timespec t{};
  t.tv_sec = ms / 1000;
  t.tv_nsec = (ms % 1000) * 1000000;
  while (nanosleep (&t, &t) < 0 && errno == EINTR)
    {
    }
  service ();
}
int
SDL_AddTimer (Uint32 p, Uint32 (*cb) (Uint32, void *), void *arg)
{
  if (!cb || !p || timer.call)
    return 0;
  serial = serial % 0x7fffffffu + 1;
  timer = { (int)serial, SDL_GetTicks () + p, p, cb, arg };
  return timer.id;
}
int
SDL_RemoveTimer (int id)
{
  if (!id || timer.id != id)
    return 0;
  timer = {};
  return 1;
}
void
SDL_PumpEvents ()
{
  service ();
  pollDevice ();
  if (in.fd < 0 || in.count || in.buttons)
    return;
  for (int i = 0; i < 16 && !in.count && !in.buttons; i++)
    {
      pollfd f{};
      f.fd = in.fd;
      f.events = POLLIN;
      unsigned char c;
      if (poll (&f, 1, 0) <= 0 || !(f.revents & POLLIN) || read (in.fd, &c, 1) != 1)
        break;
      decode (c);
    }
}
int
SDL_PushEvent (SDL_Event *e)
{
  if (!e || in.count == 32 || (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP)
      || unsigned (e->key.keysym.scancode) >= SDL_NUM_SCANCODES)
    return -1;
  auto &slot = in.queue[(in.head + in.count++) % 32];
  slot.type = e->type;
  slot.key.keysym.scancode = e->key.keysym.scancode;
  slot.key.state = e->type == SDL_KEYDOWN;
  return 1;
}
int
SDL_PollEvent (SDL_Event *e)
{
  SDL_PumpEvents ();
  if (!in.count)
    return 0;
  *e = in.queue[in.head];
  in.head = (in.head + 1) % 32;
  --in.count;
  in.keys[e->key.keysym.scancode] = e->key.state;
  return 1;
}
void
SDL_FlushEvents (int, int)
{
  in.head = in.count = 0;
  memset (in.keys, 0, sizeof in.keys);
}
const Uint8 *
SDL_GetKeyboardState (int *n)
{
  if (n)
    *n = SDL_NUM_SCANCODES;
  return in.keys;
}
int
SDL_GetModState ()
{
  return 0;
} // byte stream has no lock-key state
void
SDL_StartTextInput ()
{
  in.text = true;
}
void
SDL_StopTextInput ()
{
  in.text = false;
}
int
SDL_SetRelativeMouseMode (int enabled)
{
  in.relative = enabled;
  in.dx = in.dy = 0;
  return enabled ? 0 : -1;
}
Uint32
SDL_GetRelativeMouseState (int *x, int *y)
{
  *x = in.dx;
  *y = in.dy;
  in.dx = in.dy = 0;
  auto b = in.buttons | held;
  in.buttons = 0;
  return b;
}