#include <stdint.h>
#include "svga.h"
#include "draw.h"
#include <string.h>
#ifdef __NuttX__
#include <nuttx/cache.h>
#include <nuttx/video/fb.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#endif
namespace fallout
{
static unsigned char *view, palette[768];
static unsigned stride;
static int display = -1;
static bool paletteError;
bool
bindL8 (unsigned char *base, unsigned bytes, unsigned width, unsigned height,
        unsigned pitch, int fd)
{
  if (!base || width < 640 || height < 480 || pitch < width || bytes / pitch < height)
    return false;
  view = base + (height - 480) / 2 * pitch + (width - 640) / 2;
  stride = pitch;
  display = fd;
  paletteError = false;
  return true;
}
void
_GNW95_ShowRect (unsigned char *src, int pitch, int /*unused*/, int sx, int sy, int w,
                 int h, int x, int y)
{
  if (!view || !src || sx < 0 || sy < 0 || sx >= pitch || w <= 0 || h <= 0)
    return;
  if (w > pitch - sx)
    w = pitch - sx;
  // CE passes 1 even for multi-row windows. Caller owns source extent.
  if (x <= -w || y <= -h || x >= 640 || y >= 480)
    return;
  if (x < 0)
    {
      sx -= x;
      w += x;
      x = 0;
    }
  if (y < 0)
    {
      sy -= y;
      h += y;
      y = 0;
    }
  if (w > 640 - x)
    w = 640 - x;
  if (h > 480 - y)
    h = 480 - y;
  if ((unsigned long long)pitch * ((unsigned long long)sy + h) > SIZE_MAX)
    return;
  auto dst = view + y * stride + x;
  blitBufferToBuffer (src + (size_t)sy * pitch + sx, w, h, pitch, dst, stride);
#ifdef __NuttX__
  up_clean_dcache ((uintptr_t)dst, (uintptr_t)(dst + (h - 1) * stride + w));
#endif
}
decltype (_scr_blit) _scr_blit = _GNW95_ShowRect;
unsigned char *
directDrawGetPalette ()
{
  return palette;
}
void
directDrawSetPaletteInRange (unsigned char *rgb, int first, int count)
{
  if (!rgb || first < 0 || first >= 256 || count <= 0 || count > 256 - first)
    return;
  memmove (palette + 3 * first, rgb, 3 * count);
#ifdef __NuttX__
  unsigned char channels[3][256];
  for (int i = 0; i < 768; i++)
    channels[i % 3][i / 3] = palette[i] << 2;
  fb_cmap_s map{};
  map.len = 256;
  map.red = channels[0];
  map.green = channels[1];
  map.blue = channels[2];
  paletteError
      = display < 0 || ioctl (display, FBIOPUT_CMAP, (unsigned long)&map) < 0;
#endif
}
void
directDrawSetPalette (unsigned char *rgb)
{
  directDrawSetPaletteInRange (rgb, 0, 256);
}
#ifdef __NuttX__
int
_init_mode_640_480 ()
{
  if (display >= 0)
    return -1;
  int fd = open ("/dev/fb0", O_RDWR);
  if (fd < 0)
    return -1;
  fb_videoinfo_s vi{};
  fb_planeinfo_s pi{};
  if (ioctl (fd, FBIOGET_VIDEOINFO, (unsigned long)&vi) < 0
      || ioctl (fd, FBIOGET_PLANEINFO, (unsigned long)&pi) < 0 || pi.bpp != 8
      || vi.fmt != FB_FMT_RGB8 || vi.xres != 1024 || vi.yres != 600
      || !bindL8 ((unsigned char *)pi.fbmem, pi.fblen, vi.xres, vi.yres, pi.stride,
                  fd))
    {
      close (fd);
      return -1;
    }
  memset (pi.fbmem, 0, stride * vi.yres);
  up_clean_dcache ((uintptr_t)pi.fbmem, (uintptr_t)pi.fbmem + stride * vi.yres);
  directDrawSetPalette (palette);
  if (paletteError)
    {
      directDrawFree ();
      return -1;
    }
  return 0;
}
void
directDrawFree ()
{
  if (display >= 0)
    close (display);
  display = -1;
  view = nullptr;
}
#endif
}