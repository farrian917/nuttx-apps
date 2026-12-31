/**
 * @file fb_host.h
 * @brief Minimal NuttX framebuffer definitions for Linux host tests.
 */

#pragma once
#define FBIOGET_VIDEOINFO 1
#define FBIOGET_PLANEINFO 2
#define FBIOPUT_CMAP 3

struct fb_videoinfo_s
{
  unsigned xres, yres;
};

struct fb_planeinfo_s
{
  unsigned stride, bpp, fblen;
  void *fbmem;
};

struct fb_cmap_s
{
  unsigned first, len;
  unsigned char *red, *green, *blue;
};
