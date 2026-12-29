include $(APPDIR)/Make.defs
PROGNAME = t2gen
PRIORITY = $(CONFIG_GAMES_T2GEN_PRIORITY)
STACKSIZE = $(CONFIG_GAMES_T2GEN_STACKSIZE)
MODULE = $(CONFIG_GAMES_T2GEN)
MAINSRC = t2gen_main.c
CFLAGS += -I$(APPDIR)/games/sega_genesis/src
include $(APPDIR)/Application.mk
$(MAINCOBJ): $(TOPDIR)/include/nuttx/config.h ../src/genesis_launch.h Makefile
