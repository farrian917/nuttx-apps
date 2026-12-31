#!/usr/bin/env bash
# @file test_roadrash3.sh
# @brief Run the Road Rash 3 host replay with a supplied raw cartridge.

# Linux/WSL. Use a private build so tests never disturb NuttX objects.
set -euo pipefail
rom=$(realpath "${1:?pass the raw USA/Europe .gen ROM}")
cd "$(dirname "$0")/.."
t=tools
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/softfloat" "$work/nuttx/video"
printf '#define CONFIG_GAMES_SEGA_GENESIS_FAST_RENDER 1\n#define CONFIG_GAMES_SEGA_GENESIS_ADAPTIVE 1\n#ifndef REFERENCE\n#define CONFIG_GAMES_SEGA_GENESIS_IDLE 1\n#endif\n' > "$work/nuttx/config.h"
cp "$t/fb_host.h" "$work/nuttx/video/fb.h"
cp musashi/m68k*.[ch] "$work/"
cp musashi/softfloat/* "$work/softfloat/"
patch -s --batch -F0 -p1 -d "$work" < patches/musashi-core.patch
(cd "$work" && cc -o m68kmake m68kmake.c && ./m68kmake)
# Keep libc calls visible to the linker wrappers even with sanitizer builds.
flags=(-O2 -U_FORTIFY_SOURCE -fno-strict-aliasing -ffunction-sections -fdata-sections -Isrc -I"$work"
       -DM68K_EMULATE_010=0 -DM68K_EMULATE_EC020=0 -DM68K_EMULATE_020=0
       -DM68K_EMULATE_030=0 -DM68K_EMULATE_040=0 -DM68K_EMULATE_PMMU=0)
cc "${flags[@]}" -c "$work/m68kcpu.c" -o "$work/reference.o"
flags+=(-DGENESIS_FAST_DISPATCH -DGENESIS_COUNT_FETCHES -DGENESIS_BLOCKS)
for src in m68kcpu m68kops; do
  cc "${flags[@]}" -c "$work/$src.c" -o "$work/$src.o"
done
for mode in reference m68kcpu; do
  extra=()
  if [[ $mode == reference ]]; then extra=(-UGENESIS_BLOCKS -UGENESIS_FAST_DISPATCH -UGENESIS_COUNT_FETCHES -DREFERENCE -DGENESIS_FULL_CAPTURE); fi
  cc "${flags[@]}" "${extra[@]}" "$t/test_roadrash3.c" \
    src/{genesis_launch,genesis_vdp,genesis_render}.c z80/z80.c "$work/$mode.o" "$work/m68kops.o" \
    -Wl,--gc-sections,--wrap=mkdir,--wrap=mount,--wrap=genesis_render_paced,--wrap=usleep \
    -Wl,--wrap=ioctl,--wrap=open,--wrap=clock_gettime,--wrap=read,--wrap=poll \
    -lm -o "$work/$mode"
done
# Start at title and menu, hold B, steer right and release.
events=(500p 800p)
for ((i=980;i<2000;i+=6)); do
  events+=("${i}x")
  if ((i==1598)); then events+=(1601d); fi
  if ((i==1628)); then events+=(1631s); fi
done
GENESIS_STATIONARY=1 "$work/m68kcpu" "$rom" 1700 500p 800p
"$work/reference" "$rom" 2000 "${events[@]}" > "$work/ref.log"
"$work/m68kcpu" "$rom" 2000 "${events[@]}" | tee "$work/fast.log"
diff -u <(grep '^state ' "$work/ref.log") <(grep '^state ' "$work/fast.log")
GENESIS_OVERLOAD=1 "$work/m68kcpu" "$rom" 2000 "${events[@]}"
