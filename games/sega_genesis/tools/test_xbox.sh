#!/usr/bin/env bash
# @file test_xbox.sh
# @brief Run controller and keyboard tests against the NuttX input headers.

# Run from the Genesis directory after building the Musashi sources.
set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/nuttx"
ln -s "$(realpath ../../../nuttx/include/nuttx/input)" "$work/nuttx/input"
printf '#define FAR\n#define CODE\n#define CONFIG_INPUT_KEYBOARD 1\n' > "$work/nuttx/config.h"
printf 'struct lib_instream_s; struct lib_outstream_s;\n' > "$work/nuttx/streams.h"
  cc -O2 -ffunction-sections -fdata-sections -Isrc -Isrc/musashi-build \
    -I"$work" -D"CONFIG_GAMES_SEGA_GENESIS_INPUT_XBOX" tools/test_xbox.c \
    -Wl,--gc-sections,--wrap=open,--wrap=read,--wrap=close -o "$work/check"
  "$work/check"
  cc -O2 -ffunction-sections -fdata-sections -Isrc -Isrc/musashi-build \
    -I"$work" -D"CONFIG_GAMES_SEGA_GENESIS_INPUT_KEYBOARD" tools/test_keyboard.c \
    -Wl,--gc-sections,--wrap=read,--wrap=close -o "$work/keyboard"
  "$work/keyboard"
