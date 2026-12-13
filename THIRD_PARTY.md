# Third-party components

| Component | Files | Licence |
|---|---|---|
| **blast** (PKWARE DCL "implode" decompressor) by Mark Adler, from the zlib `contrib/` tree | `third_party/blast.c`, `third_party/blast.h` | zlib licence (see the header of `blast.h`) |
| **puff** (deflate decoder) by Mark Adler, from the zlib `contrib/` tree | `third_party/puff.c`, `third_party/puff.h` | zlib licence |
| **LZMA SDK** (7z reader) by Igor Pavlov | `third_party/lzma/` | Public domain |
| **dr_mp3**, **dr_flac**, **dr_wav** by David Reid | `third_party/dr_*.h` | Public domain (Unlicense) or MIT-0, your choice |
| **emu8950** (Yamaha YM3812 / Y8950 emulator) by Mitsutaka Okazaki | `third_party/emu8950/` | MIT |
| **OpenJPEG** 2.5.2 (JPEG 2000 decoder, for scanned manuals in PDF) by the OpenJPEG contributors | `third_party/openjpeg/` | BSD 2-clause (`third_party/openjpeg/LICENSE`) |
| **stb_vorbis** by Sean Barrett and contributors | `third_party/stb_vorbis.c` | Public domain (Unlicense) or MIT, your choice |
| **Anton** by Vernon Adams and **Barlow Semi Condensed SemiBold** by Jeremy Tribby, fonts of the settings menu (embedded in the exe) | `res/fonts/` | SIL Open Font License 1.1 (`res/fonts/OFL-*.txt`) |
| **DejaVu Sans Mono Bold** glyphs, rasterised to an 8×16 bitmap font for the settings menu when Direct3D is not available | `src/font.h` | Bitstream Vera / DejaVu font licence (free use, modification and redistribution) |

**Akuma's select-screen art** (portrait, health bar face and name pictures) by **DannyZ**, used with his permission; built into the exe from `res/akuma_dannyz/` (the portrait's 60 colours are a patch on the game's own palette file, `lrgmugs1.patch`). Not covered by the project's MIT licence: ask DannyZ before reusing it elsewhere. Turn it off with `akuma_dannyz=0` in `ssf2t.ini`.

The example bezel `artwork/example_cabinet.png` and the application icon `res/ssf2t.ico` were made for this project and are covered by the project's MIT licence.

The RTPatch reader (`src/rtpatch.h`) is original code written from the reverse-engineered format description of **rtptool** by Sandy Carter (https://github.com/bwrsandman/rtptool, MIT licence), adapted to the format version 2.00 used by the 1995 patches.

## Not included

* The game, *Super Street Fighter II Turbo* (PC CD-ROM, Eurocom / GameTek 1995, © Capcom). You need your own disc.
* The official 1.5 and 1.6 patches (free on PCGamingWiki): put them in the `patches` folder.
* The 3DO version's music: it is imported from the user's own 3DO disc.
* Third-party bezels and artwork. Put any image you like in the `artwork` folder.
