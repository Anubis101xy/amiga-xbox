XBE_TITLE = Amiga\ Xbox
SRCS = $(CURDIR)/src/main.c $(CURDIR)/src/gfx.c $(CURDIR)/src/library.c $(CURDIR)/src/util.c
NXDK_DIR ?= $(CURDIR)/nxdk
NXDK_SDL = y

include $(NXDK_DIR)/Makefile
