# Sega Genesis

Enable **Application Configuration → Games → Sega Genesis**, then select
T2GEN, Dune II, or both. Each game has its own NSH command and ROM path.

From the apps root: `git submodule update --init games/sega_genesis/musashi`.
The pinned upstream `musashi/` is shared. Only `src/musashi-build/` is patched
and generated. The launcher, VDP, renderer, controls and 68000 adapter in
`src/` build once for either game. Some shared symbols retain the t2gen prefix.

For another game add its launcher directory, source its Kconfig from the
parent Kconfig and include its enable symbol in the shared Make.defs condition.

## USB keyboard (both games)

USB keyboard is the default when supported. Override it per game under **Input device**. Enable
`USBHOST_HIDKBD` with raw scancodes and keyboard byte stream disabled.
Connect `/dev/kbda` before launch. Use arrows or WASD to move, Z/X/C for
Genesis A/B/C, Enter for Start and Esc or Q to quit. Hold directions while
pressing actions. If the device is absent or disconnects, use NSH controls.

## Xbox controls (both games)

Connect before launch. The Xbox input option prefers NXDoom's `/dev/xboxkbda`
keyboard events. Use the D-pad to move, Start to start, and A/B/X for Genesis
A/B/C. Hold Start+A+B+X for 120 guest frames to exit. If the event device is
unavailable, `/dev/xboxa` raw reports also support the left stick. If neither
opens, use NSH controls. Select NSH explicitly to ignore connected controllers.
