# Builds ssf2t.exe (32-bit Windows). Needs a MinGW-w64 i686 compiler:
#   Linux:   apt install gcc-mingw-w64-i686   then   make
#   Windows: MSYS2 "MINGW32" shell, pacman -S mingw-w64-i686-gcc make   then   make CC=gcc
CC      ?= i686-w64-mingw32-gcc
CFLAGS  ?= -O2 -Wall -Wno-unused-function
LIBS     = -lwinmm -lgdi32 -luser32 -lole32 -lshell32 -lcomdlg32
SRC      = src/loader.c third_party/blast.c third_party/stb_vorbis.c
HDR      = $(wildcard src/*.h) $(wildcard third_party/*.h)

ifeq ($(CC),cc)
CC = i686-w64-mingw32-gcc
endif

all: ssf2t.exe

ssf2t.exe: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LIBS) -static-libgcc

dist: ssf2t.exe
	rm -rf dist && mkdir -p dist/ssf2t/artwork
	cp ssf2t.exe dist/ssf2t/
	cp artwork/example_cabinet.png dist/ssf2t/artwork/
	cp README.md README.it.md LICENSE THIRD_PARTY.md dist/ssf2t/
	cd dist && zip -r ssf2t.zip ssf2t

clean:
	rm -rf ssf2t.exe dist

.PHONY: all dist clean
