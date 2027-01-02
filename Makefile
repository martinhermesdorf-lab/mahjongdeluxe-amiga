# SPDX-License-Identifier: GPL-3.0-or-later
# GCC toolchain only: m68k-amigaos-gcc, GNU as, GNU ld, libnix.
PREFIX ?= /opt/amiga
CC = $(PREFIX)/bin/m68k-amigaos-gcc
# Sources are UTF-8, the fonts and the Amiga use Latin-1.
CFLAGS = -finput-charset=UTF-8 -fexec-charset=ISO-8859-1 -m68030 -O2 -fomit-frame-pointer -Wall -Wno-misleading-indentation -Wno-pointer-sign
LDFLAGS = -mcrt=nix20 -s
EXE = MahjongDeluxe_1.3beta_GCC.exe
PF = third_party/paulaframe
OBJ = build/main.o build/mahjong.o build/scale.o build/sound.o $(PF)/paulaframe_os_extras.o

all: $(EXE)

$(EXE): $(OBJ)
	$(CC) -m68030 $(LDFLAGS) -o $@ $(OBJ)

build/%.o: src/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(if $(findstring -mcrt,$(LDFLAGS)),$(filter -mcrt=%,$(LDFLAGS))) -c -o $@ $<

build/%.o: src/%.s
	@mkdir -p build
	$(CC) -m68030 -c -o $@ $<

build/main.o: src/sound.h src/mahjong.h src/background.h src/glyphs.h src/uifont.h src/gameplay_ui.h
build/sound.o: src/sound.h $(PF)/paulaframe.h
build/mahjong.o: src/mahjong.h src/levels.h

clean:
	rm -rf build $(EXE)
