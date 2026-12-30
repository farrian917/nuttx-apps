include $(APPDIR)/Make.defs

# Local to this app, including the Musashi opcode handlers.
CFLAGS += -O2 -fno-strict-aliasing -mno-unaligned-access
MUSASHI_BUILD := src/musashi-build
PROGNAME = sega
PRIORITY = $(CONFIG_GAMES_SEGA_GENESIS_PRIORITY)
STACKSIZE = $(CONFIG_GAMES_SEGA_GENESIS_STACKSIZE)
MODULE = $(CONFIG_GAMES_SEGA_GENESIS)
MAINSRC = sega_main.c
CFLAGS += -I$(APPDIR)/games/sega_genesis/src
CSRCS = src/genesis_menu.c src/genesis_launch.c src/genesis_musashi.c src/genesis_vdp.c src/genesis_render.c $(MUSASHI_BUILD)/m68kcpu.c $(MUSASHI_BUILD)/m68kops.c
CFLAGS += -I$(APPDIR)/games/sega_genesis/$(MUSASHI_BUILD)

# Genesis uses the original 68000. Select the CPU via Musashi's own options.
CFLAGS += -DM68K_EMULATE_010=0 -DM68K_EMULATE_EC020=0 -DM68K_EMULATE_020=0
CFLAGS += -DM68K_EMULATE_030=0 -DM68K_EMULATE_040=0 -DM68K_EMULATE_PMMU=0

include $(APPDIR)/Application.mk

# Generated Make.dep drops the src/ prefix here. Rebuild on menu changes.
$(COBJS) $(MAINCOBJ): $(TOPDIR)/include/nuttx/config.h Makefile src/genesis_launch.h
$(filter %genesis_render.c$(SUFFIX)$(OBJEXT),$(COBJS)): src/genesis_scale.h

$(filter %genesis_musashi.c$(SUFFIX)$(OBJEXT),$(COBJS)): src/genesis_slice.h src/genesis_wait.h

# Only relocate the two large tables. Generate upstream opcode handlers as-is.
MUSASHI_READY := $(MUSASHI_BUILD)/.ready
MUSASHI_INPUTS := $(wildcard musashi/m68k*.c musashi/m68k*.h musashi/softfloat/*)

$(MUSASHI_READY): musashi/m68kmake.c Makefile patches/musashi-core.patch $(MUSASHI_INPUTS)
	$(Q) mkdir -p $(MUSASHI_BUILD)/softfloat
	$(Q) cp musashi/m68k*.[ch] $(MUSASHI_BUILD)/
	$(Q) cp musashi/softfloat/* $(MUSASHI_BUILD)/softfloat/
	$(Q) patch -s --batch -F0 -p1 -d $(MUSASHI_BUILD) < patches/musashi-core.patch
	$(Q) cd $(MUSASHI_BUILD) && $(HOSTCC) -o m68kmake m68kmake.c && ./m68kmake
	$(Q) touch $@

musashi/m68kmake.c:
	@echo 'Missing Musashi: run git submodule update --init --recursive in apps' >&2
	@exit 1

context:: $(MUSASHI_READY)
$(PREFIX).depend $(COBJS): $(MUSASHI_READY)
$(MUSASHI_BUILD)/m68kcpu.c $(MUSASHI_BUILD)/m68kops.c: | $(MUSASHI_READY)

clean::
	$(Q) rm -rf src/musashi-build
