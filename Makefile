# Builds ssf2t.exe (32-bit Windows). Needs a MinGW-w64 i686 compiler:
#   Linux:   apt install gcc-mingw-w64-i686   then   make
#   Windows: MSYS2 "MINGW32" shell, pacman -S mingw-w64-i686-gcc make   then   make CC=gcc
CC      ?= i686-w64-mingw32-gcc
WINDRES ?= $(patsubst %gcc,%windres,$(CC))
CFLAGS  ?= -O2 -Wall -Wno-unused-function -DOPJ_STATIC -Ithird_party/openjpeg
LIBS     = -ldinput8 -ldxguid -lwinmm -lgdi32 -luser32 -lole32 -lshell32 -lcomdlg32 -luuid
LZMA     = $(wildcard third_party/lzma/*.c)
OPL      = third_party/emu8950/emu8950.c third_party/emu8950/emuadpcm.c
OPJ      = $(wildcard third_party/openjpeg/*.c)
SRC      = src/loader.c src/unpack7z.c third_party/blast.c third_party/stb_vorbis.c third_party/puff.c $(LZMA) $(OPL) $(OPJ)
HDR      = $(wildcard src/*.h) $(wildcard third_party/*.h) $(wildcard third_party/lzma/*.h) $(wildcard third_party/openjpeg/*.h)

ifeq ($(CC),cc)
CC = i686-w64-mingw32-gcc
WINDRES = i686-w64-mingw32-windres
endif

all: ssf2t.exe

ssf2t.exe: $(SRC) $(HDR) res/ssf2t.res.o
	$(CC) $(CFLAGS) -o $@ $(SRC) res/ssf2t.res.o $(LIBS) -static-libgcc

res/ssf2t.res.o: res/ssf2t.rc res/ssf2t.ico res/logo_setup.bgra $(wildcard res/akuma_dannyz/*) $(wildcard res/fonts/*.ttf)
	$(WINDRES) -i res/ssf2t.rc -o $@

dist: ssf2t.exe
	rm -rf dist && mkdir -p dist/ssf2t/artwork
	cp ssf2t.exe dist/ssf2t/
	cp artwork/example_*.png dist/ssf2t/artwork/
	cp README.md README.it.md LICENSE THIRD_PARTY.md CHANGELOG.md dist/ssf2t/
	cd dist && zip -r ssf2t.zip ssf2t

clean:
	rm -rf ssf2t.exe dist res/ssf2t.res.o

.PHONY: all dist clean
