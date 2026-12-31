#!/usr/bin/env bash
# @file test_dune2.sh
# @brief Compare the Dune II trace with and without polling acceleration.

# Linux/WSL. Use a private build so tests never disturb NuttX objects.
set -euo pipefail
rom=$(realpath "${1:?pass the raw Europe .gen ROM}")
cd "$(dirname "$0")/.."
t=tools
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/softfloat" "$work/nuttx/video"
printf '#define CONFIG_GAMES_SEGA_GENESIS_FAST_RENDER 1\n' > "$work/nuttx/config.h"
cp "$t/fb_host.h" "$work/nuttx/video/fb.h"
cp musashi/m68k*.[ch] "$work/"
cp musashi/softfloat/* "$work/softfloat/"
patch -s --batch -F0 -p1 -d "$work" < patches/musashi-core.patch
(cd "$work" && cc -o m68kmake m68kmake.c && ./m68kmake)
# Keep libc calls visible to the linker wrappers even with sanitizer builds.
flags=(-O2 -U_FORTIFY_SOURCE -fno-strict-aliasing -ffunction-sections -fdata-sections -Isrc -I"$work"
       -DM68K_EMULATE_010=0 -DM68K_EMULATE_EC020=0 -DM68K_EMULATE_020=0
       -DM68K_EMULATE_030=0 -DM68K_EMULATE_040=0 -DM68K_EMULATE_PMMU=0)
for src in m68kcpu m68kops; do
  cc "${flags[@]}" -c "$work/$src.c" -o "$work/$src.o"
done
# Serial events only. No injected CPU or game state.
events=(940p 1010p 1080c 1160c 1250p 1350c 1450c 1550c 1650c 1750c 1850c 1950c 2050d 2130s 2170c)
for ((i=2250;i<4100;i+=160)); do events+=("${i}p" "$((i+60))z" "$((i+110))x"); done
cc "${flags[@]}" -DGENESIS_FAST_DISPATCH -DGENESIS_BLOCKS -c "$work/m68kcpu.c" -o "$work/fast.o"
for mode in FAST REFERENCE; do
  core=m68kcpu
  extra=(-DGENESIS_FULL_CAPTURE)
  if [[ $mode == FAST ]]; then core=fast; extra=(-DGENESIS_FAST_DISPATCH); fi
  cc "${flags[@]}" "${extra[@]}" -D"$mode" "$t/test_dune2.c" \
    src/{genesis_launch,genesis_vdp,genesis_render}.c z80/z80.c "$work/$core.o" "$work/m68kops.o" \
    -Wl,--gc-sections,--wrap=mkdir,--wrap=mount,--wrap=genesis_render_paced,--wrap=usleep \
    -Wl,--wrap=ioctl,--wrap=open,--wrap=clock_gettime,--wrap=read,--wrap=poll \
    -lm -o "$work/test"
  "$work/test" "$rom" 5000 "${events[@]}" 4600d 4750s | tee "$work/$mode.log"
  grep -E '^f[0-9]+ |^mission |^M30 exit' "$work/$mode.log" > "$work/$mode.txt"
done
diff -u "$work/REFERENCE.txt" "$work/FAST.txt"
printf 'PASS: Dune II mission, cursor, exit and Musashi reference checkpoints\n'
