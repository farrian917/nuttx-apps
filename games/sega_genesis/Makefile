# @file Makefile
# @brief Build the launcher and generate Musashi tables in a private directory.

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
CSRCS = z80/z80.c src/genesis_menu.c src/genesis_launch.c src/genesis_musashi.c src/genesis_vdp.c src/genesis_render.c $(MUSASHI_BUILD)/m68kcpu.c $(MUSASHI_BUILD)/m68kops.c
CFLAGS += -I$(APPDIR)/games/sega_genesis/$(MUSASHI_BUILD)

# Genesis uses the original 68000. Select the CPU via Musashi's own options.
CFLAGS += -DM68K_EMULATE_010=0 -DM68K_EMULATE_EC020=0 -DM68K_EMULATE_020=0
CFLAGS += -DM68K_EMULATE_030=0 -DM68K_EMULATE_040=0 -DM68K_EMULATE_PMMU=0

ifeq ($(CONFIG_GAMES_SEGA_GENESIS_DISPATCH),y)
CFLAGS += -DGENESIS_FAST_DISPATCH
ifeq ($(CONFIG_GAMES_SEGA_GENESIS_BLOCKS),y)
CFLAGS += -DGENESIS_BLOCKS
endif
endif

ifeq ($(CONFIG_GAMES_SEGA_GENESIS_TCM),y)
CFLAGS += -include $(APPDIR)/games/sega_genesis/src/genesis_tcm.h
endif

include $(APPDIR)/Application.mk

# Generated Make.dep drops the src/ prefix here. Rebuild on menu changes.
$(COBJS) $(MAINCOBJ): $(TOPDIR)/include/nuttx/config.h Makefile src/genesis_launch.h
$(filter %genesis_render.c$(SUFFIX)$(OBJEXT),$(COBJS)): src/genesis_scale.h src/genesis_pipeline.h src/genesis_profile.h

$(filter %genesis_musashi.c$(SUFFIX)$(OBJEXT),$(COBJS)): src/genesis_sound.h z80/z80.h src/genesis_rom_bus.h src/genesis_slice.h src/genesis_wait.h src/genesis_pace.h src/genesis_profile.h

# Only the build copy gains the optional dispatch hook. Opcode handlers stay upstream.
$(COBJS): src/genesis_tcm.h src/genesis_vdp.h src/genesis_dispatch.h src/genesis_musashi.h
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
