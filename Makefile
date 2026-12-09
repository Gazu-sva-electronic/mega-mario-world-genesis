# Local Makefile - includes SGDK makefile.gen first, then overrides release target
GDK ?= C:/sgdk

# Disable LTO entirely for Windows compatibility
EXTRA_FLAGS = -fno-use-linker-plugin -fno-lto

include $(GDK)/makefile.gen

# Override release target to compile and link without LTO
# (must come AFTER include so OUT, DEFAULT_FLAGS, etc. are defined)
release: FLAGS= $(DEFAULT_FLAGS) -O3 -fno-web -fno-gcse -fomit-frame-pointer
release: CFLAGS= $(FLAGS)
release: AFLAGS= $(FLAGS)
release: LIBMD= $(LIB)/libmd.a
release: $(OUT)/rom.bin $(OUT)/symbol.txt
release: padROM
.PHONY: release padROM