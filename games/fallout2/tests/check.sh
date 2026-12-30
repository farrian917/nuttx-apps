#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d);trap 'rm -rf "$work"' EXIT
mkdir -p "$work/nuttx"
ln -s "$(realpath ../../../nuttx/include/nuttx/input)" "$work/nuttx/input"
printf '#define FAR\n#define CODE\n#define CONFIG_INPUT_KEYBOARD 1\n' > "$work/nuttx/config.h"
printf 'struct lib_instream_s; struct lib_outstream_s;\n' > "$work/nuttx/streams.h"
for k in KEYBOARD XBOX;do
 g++ -std=c++17 -fsanitize=address,undefined -no-pie -Iport -I"$work" -DCONFIG_GAMES_FALLOUT2_$k tests/input.cc -o "$work/check"
 timeout 5 "$work/check";echo PASS-$k
done
gcc -fsanitize=address,undefined -no-pie -Werror=implicit-function-declaration -DCONFIG_GAMES_FALLOUT2_PATH='"/mnt/fallout2"' tests/launch.c fallout2_main.c -Wl,--wrap=mkdir,--wrap=mount,--wrap=statfs -o "$work/start"
(cd "$work";./start);echo PASS-launch
