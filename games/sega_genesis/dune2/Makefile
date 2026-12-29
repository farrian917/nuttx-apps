include $(APPDIR)/Make.defs
PROGNAME = dune2
PRIORITY = $(CONFIG_GAMES_DUNE2_PRIORITY)
STACKSIZE = $(CONFIG_GAMES_DUNE2_STACKSIZE)
MODULE = $(CONFIG_GAMES_DUNE2)
MAINSRC = dune2_main.c
CFLAGS += -I$(APPDIR)/games/sega_genesis/src
include $(APPDIR)/Application.mk
$(MAINCOBJ): $(TOPDIR)/include/nuttx/config.h ../src/genesis_launch.h Makefile
