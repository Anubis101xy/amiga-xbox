XBE_TITLE = Amiga\ Xbox
NXDK_DIR ?= $(CURDIR)/nxdk
NXDK_SDL = y
NXDK_CXX = y

# Launcher menu
MENU_SRCS = $(CURDIR)/src/main.c $(CURDIR)/src/gfx.c $(CURDIR)/src/library.c $(CURDIR)/src/util.c \
            $(CURDIR)/src/gamecfg.c $(CURDIR)/src/options.c $(CURDIR)/src/picture.c $(CURDIR)/src/lists.c \
            $(CURDIR)/src/launch.c $(CURDIR)/src/whd.c $(LHASA_SRCS)

# LhA unpacking for WHDLoad .lha games (lhasa, ISC licence: ext/lhasa/COPYING.md)
LHASA = $(CURDIR)/ext/lhasa
LHASA_SRCS = $(addprefix $(LHASA)/, crc16.c ext_header.c lha_decoder.c lha_endian.c lha_file_header.c \
             lha_input_stream.c lha_basic_reader.c lha_reader.c macbinary.c null_decoder.c lh1_decoder.c \
             lh5_decoder.c lh6_decoder.c lh7_decoder.c lhx_decoder.c lk7_decoder.c lz5_decoder.c \
             lzs_decoder.c pm1_decoder.c pm2_decoder.c lha_arch_amigaxbox.c)

# Glue between the menu, the Xbox and the emulator core
PORT_SRCS = $(CURDIR)/port/glue.cpp $(CURDIR)/port/compat_cpp.cpp $(CURDIR)/port/osd.c $(CURDIR)/port/vkbd.c \
            $(CURDIR)/port/plat_xbox.c $(CURDIR)/port/compat.c $(CURDIR)/port/screen.c

# UAE4All2 emulator core (GPL v2), see core/uae4all2/README.md
CORE_DIR = $(CURDIR)/core/uae4all2/src
CORE_FILES = audio autoconf blitfunc blittable blitter cfgfile cia savedisk savestate custom disk \
             drawing ersatz expansion filesys fsdb fsdb_unix gfxutil hardfile keybuf main \
             memory missing native2amiga scsi-none writelog zfile sound_sdl_new \
             m68k/fame/famec m68k/fame/m68k_intrf m68k/m68k_cmn_intrf
CORE_SRCS = $(addprefix $(CORE_DIR)/, $(addsuffix .cpp, $(CORE_FILES)))

SRCS = $(MENU_SRCS) $(PORT_SRCS) $(CORE_SRCS)

CORE_INCLUDES = -I$(CORE_DIR) -I$(CORE_DIR)/include -I$(CORE_DIR)/gp2x -I$(CORE_DIR)/menu \
                -I$(CORE_DIR)/gp2x/menu -I$(CORE_DIR)/vkbd -I$(CORE_DIR)/switch -I$(CURDIR)/port
CORE_DEFINES = -DGP2X -DPANDORA -DUSE_AUTOCONFIG -DUSE_ZFILE -DUSE_FAME_CORE -DUSE_SDL -DUSE_SDL2 \
               -DGCCCONSTFUNC= -DUSE_UNDERSCORE -DSHM_SUPPORT_LINKS=0 -DUNALIGNED_PROFITABLE \
               -DOPTIMIZED_FLAGS -DOS_WITHOUT_MEMORY_MANAGEMENT -DNO_MAIN_IN_MAIN_C \
               -DROM_PATH_PREFIX=\"D:\\\\\" -DDATA_PREFIX=\"D:\\\\\" -DSAVE_PREFIX=\"D:\\\\\" \
               -DTHUMB_PREFIX=\"D:\\\\\" -DTMP_PREFIX=\"D:\\\\\" \
               -DVERSION_MAJOR=\"2\" -DVERSION_MINOR=\"12\" -DVERSION=\"amiga-xbox\"

CFLAGS += -O2 -I$(CURDIR)/port
# the emulator needs more than the default 64 KB of stack
LDFLAGS += -stack:1048576
# symbol map, to turn crash addresses in the log back into function names
LDFLAGS += -lldmap:$(CURDIR)/main.map

include $(NXDK_DIR)/Makefile

# Flags for the core and glue only (not for nxdk's own libraries)
CORE_OBJS = $(CORE_SRCS:.cpp=.obj) $(CURDIR)/port/glue.obj $(CURDIR)/port/compat_cpp.obj
$(CORE_OBJS): CXXFLAGS += -O2 -fno-exceptions -fno-rtti -I$(CURDIR)/port/posix $(CORE_INCLUDES) \
                          $(CORE_DEFINES) -include $(CURDIR)/port/compat.h -Wno-everything
$(CURDIR)/port/compat.obj $(CURDIR)/port/plat_xbox.obj $(CURDIR)/port/osd.obj $(CURDIR)/port/screen.obj: CFLAGS += -I$(CURDIR)/port/posix -O2
