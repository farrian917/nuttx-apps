include $(APPDIR)/Make.defs
PROGNAME = fallout2
PRIORITY = $(CONFIG_GAMES_FALLOUT2_PRIORITY)
STACKSIZE = $(CONFIG_GAMES_FALLOUT2_STACKSIZE)
MODULE = $(CONFIG_GAMES_FALLOUT2)
MAINSRC = fallout2_main.c
EXTOBJS = fo2_native.o
include $(APPDIR)/Application.mk

CE_INPUTS := $(wildcard engine/*.cc engine/*.h port/* third_party/zlib/* third_party/fpattern/src/* third_party/fpattern/include/fpattern/*)
fo2_native.o: $(CE_INPUTS) Makefile engine.sh $(TOPDIR)/include/nuttx/config.h
	$(Q) bash engine.sh "$(TOPDIR)" "$(APPDIR)"
$(MAINCOBJ): $(TOPDIR)/include/nuttx/config.h port/diag.h
clean::
	$(Q) rm -rf .ce-build fo2_native.o
