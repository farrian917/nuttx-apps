# Dune II — The Battle for Arrakis (Europe)

Enable **Dune II - The Battle for Arrakis (Europe)** in the NuttX Games → Sega Genesis
menu (`CONFIG_GAMES_DUNE2`). This is a separate NSH command, not a T2GEN
mode. Both games can be enabled; they share one Musashi core, VDP, renderer
and launch lock. The shared code lives in `../src` and is built even if
its NSH command is disabled. From the apps repo initialize the dependency:

```sh
git submodule update --init games/sega_genesis/musashi
```

Target: mthCoreH743-v1, flat NuttX, LTDC L8, DMA2D and external SDRAM.
Default priority 100, stack 16384, 1024x600 output, USB keyboard when available. 800x480
selects a centered viewport on the larger LCD, not new panel timings.
The Xbox option requires USBHOST_XBOXCONTROLLER and tries /dev/xboxkbda before /dev/xboxa.

Extract the raw 1 MiB European `.gen` (CRC32 B58AE71D) to the FAT microSD
root as `dune2.gen`. No ROM is embedded. At the NSH prompt:

```sh
dune2
```

The default path is `/mnt/dune2.gen`; `/mnt/` paths trigger an automatic
mount of `/dev/mmcsd0p0`. Override in menuconfig or with `dune2 /path/file.gen`.
USB keyboard: arrows/WASD move, Z/X/C map to A/B/C, Enter is Start,
Esc or Q exits. Select a House with left/right and confirm with C.

NSH: use P for Start, A/D for left/right, S to stop, W/V for up/down pulses,
Z/X/C for Mega Drive A/B/C, Q to exit. Xbox: D-pad (left stick with raw input),
A/B/X for A/B/C and Start. Hold Start+A+B+X to quit.

The European profile uses PAL status, 313 lines, 224 active lines and
50 guest frames per second with three presentations per five updates
(target 30 FPS). The 68000 sees mirrored 8 KiB sound RAM; there is no Z80
execution or audio. The wait optimization checks the actual instruction
bytes and skips only complete repeated RAM comparisons inside one slice.
No ROM or Musashi opcode patches are needed for Dune II.

## Host check

From this directory on Linux/WSL with GCC, bash, patch and the submodule:

```sh
bash tools/test_dune2.sh /absolute/path/to/dune2.gen
```

The test uses the real no-argument entry, ROM loader, 68000, VDP and CPU
compositor. It substitutes a virtual clock, mount, LCD and serial input.
It checks a mission cursor move and stop, then exits at 5000 guest frames.
Checkpoint hashes and counters must match a second run with wait skipping
disabled. It does not measure board speed, exercise DMA2D or test USB.
