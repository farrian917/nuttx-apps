#!/usr/bin/env bash
# Linux/WSL. Use a private build so tests never disturb NuttX objects.
set -euo pipefail
rom=$(realpath "${1:?pass the raw USA/Europe .gen ROM}")
cd "$(dirname "$0")/.."
t=tools
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/softfloat" "$work/nuttx/video"
touch "$work/nuttx/config.h"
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
cc "${flags[@]}" "$t/test_roadrash3.c" \
    src/{genesis_launch,genesis_vdp,genesis_render}.c "$work/"{m68kcpu,m68kops}.o \
    -Wl,--gc-sections,--wrap=mkdir,--wrap=mount,--wrap=t2gen_render_paced,--wrap=usleep \
    -Wl,--wrap=ioctl,--wrap=open,--wrap=clock_gettime,--wrap=read,--wrap=poll \
    -lm -o "$work/test"
# Start at title and menu, hold B, steer right and release.
events=(500p 800p)
for ((i=980;i<2000;i+=6)); do
  events+=("${i}x")
  if ((i==1598)); then events+=(1601d); fi
  if ((i==1628)); then events+=(1631s); fi
done
"$work/test" "$rom" 2000 "${events[@]}"
