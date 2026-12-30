#!/bin/bash
# Private C++ include order: STL, then NuttX libc, never newlib libc.
set -euo pipefail
nx=$1; apps=$2
mkdir -p .ce-build
cpu="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard"
cc=arm-none-eabi-gcc
cxx=arm-none-eabi-g++
mapfile -t dirs < <($cxx $cpu -E -x c++ -v /dev/null 2>&1 | awk '/^ .*include\/c\+\+\// {print $1}')
[[ ${#dirs[@]} -ge 2 ]]
export common="$cpu -Os -Werror=return-type -mno-unaligned-access -fshort-enums -fno-strict-aliasing -fstack-usage -ffunction-sections -fdata-sections -D__NuttX__ -Iport -iquote engine -Ithird_party/zlib -DHAVE_UNISTD_H -Ithird_party/fpattern/include"
export os="-isystem $nx/include -I$apps/include"
export cpp="-std=gnu++17 -fno-exceptions -fno-rtti -nostdinc++ -isystem ${dirs[0]} -isystem ${dirs[1]} -include stdlib.h -include string.h -include math.h"
printf '%s\n' engine/*.cc port/io.cc | xargs -P 8 -n1 bash -c 'case "$0" in engine/object.cc|engine/cache.cc|engine/dictionary.cc|engine/tile.cc|engine/draw.cc) opt="-O2 -funroll-loops";; *) opt="";; esac; arm-none-eabi-g++ $common $cpp $os $opt -c "$0" -o ".ce-build/${0##*/}.o"'
for f in port/*.c third_party/zlib/*.c third_party/fpattern/src/fpattern.c;do
  $cc $common $os -D__unix -c "$f" -o ".ce-build/${f##*/}.o"
done
objects=()
for f in engine/*.cc port/io.cc port/*.c third_party/zlib/*.c third_party/fpattern/src/fpattern.c;do [[ $f == port/session.c ]] || objects+=(".ce-build/${f##*/}.o");done
arm-none-eabi-ld --fatal-warnings -r "${objects[@]}" -o .ce-build/engine.o
arm-none-eabi-objcopy --redefine-sym malloc=ce_malloc --redefine-sym free=ce_free \
  --redefine-sym realloc=ce_realloc --redefine-sym strdup=ce_strdup .ce-build/engine.o
arm-none-eabi-ld --fatal-warnings -r .ce-build/engine.o .ce-build/session.c.o -o fo2_native.o
arm-none-eabi-size fo2_native.o
