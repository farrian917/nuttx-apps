#!/usr/bin/env bash
set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/nuttx"
touch "$work/nuttx/config.h"
cc -O2 -Isrc -I"$work" '-DCONFIG_GAMES_DUNE2_ROM_PATH="/mnt/dune2.gen"' \
   '-DCONFIG_GAMES_T2GEN_ROM_PATH="/mnt/t2.gen"' tools/test_mount.c \
   src/genesis_launch.c dune2/dune2_main.c t2gen/t2gen_main.c \
   -Wl,--wrap=statfs,--wrap=mkdir,--wrap=mount,--wrap=open -o "$work/test"
"$work/test" "$1" "$2"
echo 'PASS: alternating launches, missing ROM, remount and genuine ENOTDIR'
