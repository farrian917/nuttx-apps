/* Host checks for USB keyboard events, using the target event definitions. */
#include <sys/types.h>
#include <stdint.h>
#include <assert.h>
#include <nuttx/input/keyboard.h>
#include "t2gen_musashi.c"

static struct keyboard_event_s queue[32];
static unsigned count, pos;
static int failure;

ssize_t __wrap_read(int fd, void *buf, size_t len)
{
  assert(fd == 42 && len == sizeof(queue[0]));
  if (pos == count)
    {
      errno = failure ? ENODEV : EAGAIN;
      return -1;
    }
  memcpy(buf, &queue[pos++], len);
  return len;
}

int __wrap_close(int fd)
{
  assert(fd == 42);
  return 0;
}

static void send_key(unsigned type, unsigned code)
{
  queue[count++] = (struct keyboard_event_s){.type=type, .code=code};
}

int main(void)
{
  struct usb_pad pad = {.fd = 42};
  unsigned keys[] = {'w', 'S', 'a', 'd', 'Z', 'x', 'C', '\n'};
  for (unsigned i = 0; i < 8; i++)
    {
      send_key(KEYBOARD_PRESS, keys[i]);
      assert(!usb_poll(&pad) && g_buttons == (1u << i));
      assert(!usb_poll(&pad) && g_buttons == (1u << i));
      send_key(KEYBOARD_RELEASE, keys[i]);
      assert(!usb_poll(&pad) && !g_buttons);
    }
  send_key(KEYBOARD_SPECPRESS, KEYCODE_LEFT);
  send_key(KEYBOARD_PRESS, 'a');
  send_key(KEYBOARD_PRESS, 'x');
  send_key(KEYBOARD_RELEASE, 'a');
  assert(!usb_poll(&pad) && g_buttons == (PAD_LEFT | PAD_B));
  send_key(KEYBOARD_SPECREL, KEYCODE_LEFT);
  assert(!usb_poll(&pad) && g_buttons == PAD_B);
  send_key(KEYBOARD_RELEASE, 'q');
  assert(!usb_poll(&pad));
  send_key(KEYBOARD_PRESS, 27);
  assert(usb_poll(&pad));
  send_key(KEYBOARD_PRESS, 'Q');
  assert(usb_poll(&pad));
  failure = 1;
  assert(!usb_poll(&pad) && pad.fd < 0 && !g_buttons);
  puts("PASS USB keyboard: hold, release, simultaneous keys, aliases, exit and input loss");
}
