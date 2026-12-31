#!/usr/bin/env bash
# @file test_render.sh
# @brief Check indexed composition and page reuse without a cartridge or LCD.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/nuttx/video"
touch "$work/nuttx/config.h"
cp tools/fb_host.h "$work/nuttx/video/fb.h"
flags=(-O2 -g -Isrc -I"$work" -ffunction-sections -fdata-sections
       -Wl,--gc-sections -fno-strict-aliasing -fsanitize=address,undefined
       -fno-sanitize-recover=all -no-pie)
check() {
  local name=$1
  shift
  cc "${flags[@]}" "$@" "tools/test_$name.c" -o "$work/$name"
  "$work/$name"
}
check sound z80/z80.c
check raster src/genesis_vdp.c -Wl,--wrap=ioctl
flip() {
  check flip src/genesis_vdp.c -Wl,--wrap=ioctl -DCONFIG_STM32_DMA2D \
    -DCONFIG_ARCH_CHIP_STM32H743XI -DCONFIG_STM32_LTDC
}
flip
check scale
check rom_bus
check blocks
flags+=(-DCONFIG_GAMES_SEGA_GENESIS_FAST_RENDER)
flip
check scale
check bands
check bands -DCONFIG_GAMES_SEGA_GENESIS_PIPELINE
check raster src/genesis_vdp.c -Wl,--wrap=ioctl
for size in 0 64 65536 131072; do
  check compositor -DCONFIG_GAMES_SEGA_GENESIS_CACHE_SIZE="$size"
done
