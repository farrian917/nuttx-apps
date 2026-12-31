#!/usr/bin/env bash
# @file test_mount.sh
# @brief Test the SD browser against a temporary cartridge directory.

set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/nuttx" "$work/library" "$work/library/dir.gen"
touch "$work/nuttx/config.h" "$work/library/invalid.gen" "$work/library/README.txt"
cp "$1" "$work/library/a Dune.MD"
cp "$2" "$work/library/B.gen"
cp "$3" "$work/library/c.BIN"
python3 - "$work/library/demo.gen" <<'PY'
import sys
rom=bytearray(1024)
rom[:8]=bytes.fromhex('00ffff00 00000200')
rom[256:260]=b'SEGA'
rom[512:514]=b'\x60\xfe'
open(sys.argv[1],'wb').write(rom)
PY
cc -O2 -Isrc -I"$work" tools/test_mount.c sega_main.c src/genesis_launch.c \
  -Wl,--wrap=statfs,--wrap=mkdir,--wrap=mount,--wrap=open,--wrap=opendir -o "$work/test"
"$work/test" "$work/library"
echo 'PASS: sorted scan, renamed games, generic ROM, return, busy, mount errors'
