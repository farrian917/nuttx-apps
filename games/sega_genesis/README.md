# Sega Genesis on NuttX

## Install a cartridge

1. On a FAT microSD card make a folder called `sega` in the root. Copy raw,
   non-interleaved `.gen`, `.md` or `.bin` cartridges there. Extract ZIPs first.
2. Insert the card and type `sega` at the NSH prompt. The application mounts
   `/dev/mmcsd0p0` if necessary and scans `/mnt/sega` (one level, sorted,
   case-insensitive extensions). It scans `/mnt` instead if the folder is absent.
3. Choose a filename. USB: arrows and Enter; Xbox: D-pad and A or Start;
   NSH: number and Enter. Esc, B or Q respectively close the menu. Quit a game to return to the list. Exit the menu and
   run `sega` again after changing files. `sega /mnt/sega/example.gen` skips
   the list and returns directly to NSH after play.

The scanner checks the file size (512 bytes to 8 MiB, even), SEGA header
and reset vector. Only the selected ROM is loaded in full. CRC32 selects
known settings for T2, Dune II and Road Rash 3, regardless of filename.
Other cartridges
use a generic profile with region detection, not a whitelist. Compatibility
varies: no Z80 execution, sound, bank switching or persistent cartridge saves.

## Build once

From the apps root: `git submodule update --init games/sega_genesis/musashi`.
Under **Application Configuration → Games → Sega Genesis**, set shared
priority (100), stack (16384 bytes), display resolution and input. There are
no per-game build settings. Modes: 320x240, 640x480, 800x640, 1024x768 and
1024x600 (default). The viewport is centered and fitted to the physical LCD;
this setting does not reprogram panel timing. The nxt2 preset supports FAT
long filenames up to 96 characters. ROMs are not included in the firmware.

## Change resolution without restarting

Press **R** (USB keyboard or NSH) or **Y** (Xbox 360) in the list or
while playing. Each press advances one mode. The menu shows the selected
size. The renderer applies it at the next presentation, without resetting
the cartridge. The selection carries over between games; reboot restores
the menuconfig startup default. On the 1024x600 LCD, 800x640 fits as
750x600 and 1024x768 fits as 800x600. Other choices display at their
requested size.

## Return to the game list

Hold Xbox **Start** or USB keyboard **Enter** continuously for three
seconds. A short press still sends Start to the game. The long hold ends
the current session (no save state) and opens the game list, even after
a direct ROM launch. Release Start before choosing another title.

## In-game controls

NSH: P starts, A/D move, S centers, W/V pulse up/down, Z/X/C map to A/B/C,
Q quits. In Dune II, confirm the House with C. In Road Rash 3, hold X
to accelerate.

## USB keyboard (all games)

USB keyboard is the default when supported. Override it per game under **Input device**. Enable
`USBHOST_HIDKBD` with raw scancodes and keyboard byte stream disabled.
Connect `/dev/kbda` before launch. Use arrows or WASD to move, Z/X/C for
Genesis A/B/C, Enter for Start and Esc or Q to quit. Hold directions while
pressing actions. If the device is absent or disconnects, use NSH controls.

## Xbox controls (all games)

Connect before launch. The Xbox input option prefers NXDoom's `/dev/xboxkbda`
keyboard events. Use the D-pad to move, Start to start, and A/B/X for Genesis
A/B/C. Hold Start+A+B+X for 120 guest frames to exit. If the event device is
unavailable, `/dev/xboxa` raw reports also support the left stick. If neither
opens, use NSH controls. Select NSH explicitly to ignore connected controllers.
