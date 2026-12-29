# T2GEN on NuttX

From the `apps` repository root, initialize the pinned [Musashi](https://github.com/kstenerud/Musashi) CPU core before building:

```sh
git submodule update --init --recursive -- games/sega_genesis/musashi
```

The build uses the host C compiler (`HOSTCC`) and `patch`. It copies the
upstream sources to `../src/musashi-build` and applies `../patches/musashi-core.patch`
to put the jump and cycle tables in SDRAM and avoid NuttX register macro
collisions. `m68kmake`
generates the normal Musashi instruction handlers. No post-generation edits
or replacement opcodes are used. The adapter can skip repeated idle polling
within a scanline after Musashi executes a verified loop. Do not edit the
generated directory; `make clean` removes it.

Enable **Games → Sega Genesis → T2GEN** in NuttX menuconfig. The default `t2gen` command
loads `/mnt/t2.gen` from microSD and starts playback on `/dev/fb0`. Set
**ROM path** to use a different file. For NSH controls, press P to start,
A/D to move, S to stop, W/V for up/down, Z/X/C for actions and Q to exit.
