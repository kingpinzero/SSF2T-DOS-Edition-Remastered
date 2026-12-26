# SSF2T DOS Edition Remastered

![SSF2T DOS Edition Remastered](docs/logo.png)

**The forgotten PC CD-ROM version of *Super Street Fighter II Turbo* (Eurocom / GameTek, 1995), running natively on modern Windows. No DOSBox, no compromises: its exclusive CD soundtrack plays, and gamepads, CRT filters, bezels and a full settings menu are added on top.**

*[Leggimi in italiano](README.it.md)*

![Title screen with the CRT filter and the example bezel](docs/screenshots/title.png)

<p align="center"><a href="https://www.paypal.com/donate?business=9AU7V4X7P2UEN&no_recurring=0&currency_code=EUR&item_name=To+support+more+projects+and+development+costs.+Anything+helps%2C+even+a+coffee%21+Thanks+from+the+bottom+of+my+heart%21"><img src="https://www.paypalobjects.com/en_US/IT/i/btn/btn_donateCC_LG.gif" alt="Donate with PayPal"></a><br>
<i>Enjoying it? Support the development of this and future projects with a donation, even just a coffee ☕ Thank you from the bottom of my heart ❤️</i></p>

## 🥋 New in v1.7: training mode

![TRAINING in the main menu, and a training fight](docs/screenshots/training.png)

* **🥋 TRAINING in the game's own main menu**, under VS CHALLENGE: you choose both fighters and the stage. No clock, no KO, energy that comes back, Super bars always full.
* **🛡️ An opponent who does what you tell him** (*F1 → Cheats*): stands still, crouches, jumps or blocks.
* **📳 Rumble** for Xbox pads and compatibles: the harder the hit, the more you feel it.

## 🔥 New in v1.6: EX, and diagonals that work

![The EX logo and the stick calibration](docs/screenshots/ex_and_pad.png)

* **🔥 EX** under the logo, in the menu where you choose the mode.
* **🎮 Calibrate the stick** (*F1 → Controls*): let go of it, turn it, do a few quarter circles, and the program adapts to your pad.
* **↘️ Help with the diagonals**, for sticks and d-pads: a diagonal crossed too quickly is no longer lost.

## 📺 New in v1.5: widescreen and save states

![16:9 widescreen: Guile, Cammy, Vega and Dhalsim's stages](docs/screenshots/widescreen.png)

* **📺 Real 16:9 in fights, in all 16 stages** (*F1 → Video*). Nothing stretched, nothing cut: you see about a third more of each stage.
* **💾 Save states**: **F5** saves the fight, **F8** loads it (even after closing the game), **F6** changes slot.
* **🐞 Two more bugs of the 1995 game fixed**: the hang after the last boss and the silent staff roll with MIDI music.

## 🔥 New in v1.4: the Akuma update

![Akuma in the roster](docs/screenshots/akuma_select.png)

* **👹 Akuma joins the roster.** His own box on the select screen, next to M. Bison, **and in VS CHALLENGE**. No code, no shortcut: just pick him. **Each punch and kick gives him a different gi**. Next to Ken there is a **"?"** too: a random fighter among the 16. Purists can turn both off.
* **💀 Shun Goku Satsu, the way it should be.** The screen goes white, the hits flash, the opponent drops. A knockout gives **SUPER COMBO FINISH** with its bonus and the **天** kanji burning behind the fighters, as on the Dreamcast. Then Akuma turns his back and strikes **his 天 pose**. Every time.
* **🟣 Shin Akuma.** Hold Back while choosing Akuma: **purple gi** (or five more colours, by button), **purple fireballs**, **two fireballs in the air** (made by the game's own projectile code), more damage, a faster stance and walk. **Shin Gouki** with the Japanese names.
* **💬 Win quotes** for Akuma, a random one at every win, in the game's own font. Write your own in `mods\akuma_quotes.txt`.
* **🎯 Shoulder buttons and Super Combo hotkey.** LB / LT (L1 / L2) can be any button, or all three punches / kicks. **LB + LT fires the Super Combo** of any fighter.
* **💿 A brand new installer**, drawn in the style of the game: pick the disc image (or drag it in), the patches, **where to install**, a **desktop shortcut**, and your **box, disc and manual scans**. It makes sure you end up on **version 1.6**.
* **🖼️ EXTRA tab** in the F1 menu: your covers, disc and manual as thumbnails and full screen with zoom. Scanned PDF manuals are split into pages by themselves, JPEG 2000 included.
* **⚡ Steadier fights** at every turbo speed, and a **new logo**, in the installer and in the F1 menu.

![The new installer](docs/screenshots/installer.png)

## Why this version matters

The 1995 DOS port of *Super Street Fighter II Turbo* is one of the most unusual versions of the game, and one of the easiest to lose:

* **🎵 A soundtrack you won't hear anywhere else.** The CD-ROM edition has its own arranged music, played as CD audio tracks. It isn't in the arcade original, the floppy release (which uses MIDI) or any later collection, and many players consider it one of the best soundtracks *Super Turbo* ever had.
* **🥊 Giant sprites.** At the 320×200 DOS resolution the fighters fill much more of the screen than in other versions, which gives fights an in-your-face feel.
* **🎨 Its own palettes.** Several colour choices differ from the original and give the port a look of its own.

Running it today is a chore: DOS extender, CD checks, Sound Blaster setup, CD audio that emulators often get wrong, and a frame-rate bug in the options screen that has been there since 1995. **This project makes the original disc playable again with one click, and keeps it playable.** The game's own code and data are used unchanged, so what you see and hear is the 1995 version.

## What the remaster adds

![The F1 settings menu](docs/screenshots/settings_menu.png)

* **⚙️ In-game settings menu (F1 or Back + Start)**, usable with keyboard or pad, with the game paused while it is open
* **📺 Modern video**: Direct3D 11, window or borderless fullscreen (Alt + Enter), 4:3 / integer-scaled / stretched, and **Sharp, Smooth, Scanline and CRT** filters (curvature, phosphor mask, glow, vignette)
* **↔️ 16:9 widescreen in fights**: a wider view of all 16 stages, without stretching or cropping
* **🥋 Training mode**, in the main menu under VS CHALLENGE
* **💾 Save states**: four slots on disk, F5 / F8 / F6
* **🖼️ Artwork and bezels**: drop any PNG/JPG into `artwork`. Opaque images fill the sides; transparent bezels go over the game, with adjustable game size. An original cabinet example is included.
* **🎮 Gamepads**: XInput (Xbox and compatibles) and DirectInput (**PlayStation DualSense / DualShock 4** and other pads) for two players, remappable buttons, D-pad and stick with **calibration and help with the diagonals**, and working game menus
* **🕹️ The 3DO soundtrack**: import the stage themes from your own 3DO disc and play them here
* **🎹 MIDI and FM music too** (with the 1.5 patch): besides the CD soundtrack you can pick the game's own **General MIDI** music (Windows synthesizer) or its **FM** version on an emulated OPL2 chip, the classic Sound Blaster sound
* **🎵 The CD soundtrack**, read from your own disc image and mixed with the original sound effects, with separate music and effects volume
* **👹 Akuma in the roster** with his win quotes, a reworked **Shun Goku Satsu** (SUPER COMBO FINISH, the 天 behind the fighters, his 天 pose) and **Shin Akuma** (purple, two air fireballs, more damage); old "Super" versions of any fighter with one button held
* **🖼️ EXTRA tab**: your box, disc and manual scans (PNG, JPG or PDF) in the F1 menu, chosen in the installer or put in the `extra` folder
* **🎯 Shoulder buttons and Super Combo hotkey**: LB / LT (L1 / L2) to any button or 3-punch / 3-kick, LB + LT for the fighter's Super Combo
* **📜 Move list panels**: at the sides of the game, the Super Combo, special moves and tips of your character, changing with the cursor on the select screen
* **🎵 Music speed-up fix**: the fast "near KO" music no longer carries over into the next rounds (a bug of the 1995 game)
* **🌍 Multi-language**: English, Italiano, Português, Español (menu and setup)
* **💿 One-click setup** from almost any disc image (CUE/BIN, MDS/MDF, CCD/IMG, NRG, ISO + MP3/OGG/FLAC/WAV tracks), or from an existing installation, **and the official 1.5 / 1.6 patches applied automatically**
* **📁 Fully portable**: one folder and relative paths only. Rename it, move it, put it on a USB stick.
* **🐞 Bugs of the original 1995 game, fixed** (in memory, while it runs: your files are never touched):
  * the options screen running far too fast, thanks to a proper frame limiter
  * the "near KO" music carrying over into the next rounds
  * the computer's Akuma flying *backwards* across the screen with his own Shoryuken: the game lost the minus sign of his speed
  * the computer's Akuma stuck in his falling pose after an air fireball thrown almost on the ground
  * the game hanging forever after the last fight, when the winner's ending begins in the stage (Guile's, for one)
  * the silent staff roll with MIDI and FM music
* **📸 F12 screenshots**

The game's own code runs natively, with these few corrections applied in memory. No game file is part of this project. **You need your own copy of the CD.**

---

## Quick start

1. Download `ssf2t.zip` from the [Releases](../../releases) page, or [build it](#building), and extract it to any folder.
2. Put the official **1.5 and 1.6 patches** (free on [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Super_Street_Fighter_II_Turbo)) in a `patches` folder next to it, or drag them onto the installer later: **version 1.6 is required**.
3. Run **`ssf2t.exe`**. The installer opens: choose **your disc image** (or drag it onto the window; one in **`disc\DOS`** is found by itself), tick the desktop shortcut if you want it, press **Install** and then **Play**.

To run the setup again (for example with a better image), start `ssf2t.exe --setup`, or delete the `game` folder.

### Supported disc images

| Format | Notes |
|---|---|
| **.cue + .bin** | single-file or one file per track. Tracks can also be **WAV, MP3, OGG or FLAC** (`FILE "x.mp3" MP3` etc.) |
| **.mds + .mdf** | Alcohol 120% |
| **.ccd + .img** (+ .sub) | CloneCD |
| **.nrg** | Nero (v1 and v2, DAO and TAO) |
| **.iso + audio files** | a data-track ISO with the audio tracks next to it as WAV/MP3/OGG/FLAC. Any name works as long as it contains the track number (`Track 02.mp3`, `SF2 - 02.flac`…) |
| **.bin / .img without a sheet** | data track only: the game works, but without music |

The image must be the **CD version**. That is the one with the Red Book soundtrack; the floppy version uses MIDI and is not supported.

**Already have an installed game folder?** Cancel the file picker. The setup then offers to copy an existing installation (for example one already patched to **1.6**), and afterwards asks for the disc image to take the music from.

### Supported game versions

| Version | `SF2TURBO.EXE` | |
|---|---|---|
| 1.0, original CD (US) | 1,900,544 bytes, CRC32 `bf996840` | installed from the disc by the setup |
| 1.5, official US patch | 1,908,736 bytes, CRC32 `8720f0dc` | 1.0 + the 1.5 patch |
| 1.6, official patch | 1,818,624 bytes, CRC32 `e656242b` | 1.5 + the 1.6 patch: **required** since v1.4 (the installer applies the patches) |

### Official patches: the `patches` folder

Version 1.0 has bugs that the official patches fix, Akuma's included. The 1.5 patch also adds the MIDI music, the sound card setup and more. Put the patches in a **`patches`** folder next to `ssf2t.exe`, exactly as you downloaded them. They are free on [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Super_Street_Fighter_II_Turbo). The setup applies them automatically, in the right order:

```
ssf2t\
  patches\
    ssf2t.zip                  1.0 -> 1.5 (US)
    SF2TUSC6.ZIP               1.5 -> 1.6
    pat-01643-ssf2tukc5.7z     1.0 -> 1.5 (UK)
    pat-01643-ssf2tukc6.7z     1.5 -> 1.6
```

* `.zip`, `.7z`, self-extracting `.exe` and plain `PATCH.RTP` files are all read, also archives inside archives.
* Each patch carries checksums of the files it starts from, so the loader picks only the ones that fit your files and chains them (1.0 → 1.5 → 1.6). The others are skipped and nothing is touched. A patch is applied whole or not at all.
* Patches added later are applied at the next start, with no need to run the setup again. `ssf2t.log` lists what was applied.
* The patches are read by the loader's own RTPatch reader, and the result is identical, byte for byte, to the original DOS `PATCH.EXE`.

The UK 1.5 patch is for the UK disc. Only the US disc has been tested so far: if you have a UK disc and it is not recognised, please open an issue with the size and CRC shown in the message.

Any other executable is rejected with a message showing its size and CRC. See [docs/PORTING.md](docs/PORTING.md) to add a version.

---

## Folder layout and portability

Everything lives next to `ssf2t.exe`, and only **relative paths** are used. You can **rename or move the folder**, put it on a USB stick or another PC, and it keeps working.

```
ssf2t\
  ssf2t.exe        the loader
  ssf2t.ini        your settings (created on first change)
  ssf2t.log        log of the last run (useful for bug reports)
  artwork\         bezels / backgrounds (PNG, JPG, BMP)
  screenshots\     F12 screenshots
  saves\           save states (F5)
  game\            created by the setup: the game files (high scores are saved here too)
  cd\              created by the setup: what the game sees on its "CD" (drive Q:)
  audio\           created by the setup: one WAV per CD audio track + disc.txt
```

`game`, `cd` and `audio` are made from your own disc. Don't share them.

---

## Controls

| Key | Action |
|---|---|
| **F1**, or **Back + Start** on the pad | settings menu (the game pauses) |
| **Alt + Enter** | window / borderless fullscreen |
| **F12** | screenshot |
| **F5** / **F8** | save / load the fight |
| **F6** | next save slot (1-4) |

**Save states** are made during a fight and can be loaded from any screen, also after closing the game. They hold a copy of the game's memory, so they work only with the version of `ssf2t.exe` that made them, and must not be shared.

**Gamepad** (XInput: Xbox 360 / One / Series and compatibles; DirectInput: PlayStation DualSense and DualShock 4 over USB or Bluetooth, and other pads). On a PlayStation pad, Square / Cross / Circle / Triangle are X / A / B / Y, L1 / R1 / L2 / R2 are LB / RB / LT / RT, Create (Share) is Back and Options is Start. Xbox pads come first, then the others. Controller 1 is player 1 and controller 2 is player 2. The D-pad or the left stick moves. The default buttons are **X Y RB** for punches (light, medium, heavy) and **A B RT** for kicks. **Start** works as Enter and **Back** as Esc. The pad works in the game's menus too.

Keep the game's own control options set to **keyboard**: the pad sends the keys configured for each player.

## Secrets of the PC version

The original codes work, keyboard or pad:

* **Play as Akuma**: on the player select screen, rest the cursor about 2 seconds each on **Ryu → T. Hawk → Guile → Cammy → Ryu**, then press **Jab** (light punch). Be quick between stops: the select screen has a time limit.
  **Shortcut:** set *F1 → Game → Akuma* to *Back/Tab + Jab*. Then put the cursor on Ryu, hold **Back** on the pad (or **Tab** on the keyboard) and press Jab. The loader completes the game's own code for you, so it works exactly like the original.
* **"Super" (old) version of a character**: select with Jab, quickly enter the character's 4-direction code, then press Jab again. For example, Ryu is Right, Right, Right, Left. You only have about one second.
  **Shortcut:** set *F1 → Game → Super characters* to *Hold Start/Backspace*. Then hold **Start** on the pad (or **Backspace** on the keyboard) while you select the character with any button. The loader types the game's own code for that character, so it works exactly like the original (you hear the character's name again). Super versions have no Super Combo.
* **Colours**: each punch and kick button picks a different colour, for Akuma and Shin Akuma too (when both players choose the same one, player 2 gets the next). Holding one or two buttons while choosing gives two more.

### Music: CD, General MIDI or FM

The 1.5 patch added the game's MIDI soundtrack (`midi` folder), the same one as the floppy version. Choose it in *F1 → Audio → Music*; it takes effect the next time you start the game:
* **CD audio** (default): the CD soundtrack, the one this edition is famous for.
* **General MIDI**: the General MIDI files, played by the Windows MIDI synthesizer (Microsoft GS Wavetable Synth, or the default MIDI device).
* **FM (OPL2)**: the FM files on an emulated Yamaha YM3812 with the game's own instrument banks (`drv\melodic.bnk`, `drv\drum.bnk`): the sound of a 1995 Sound Blaster.

The loader plays the files itself (the HMI drivers of the game are not used). The MT-32 files are not supported.

### The 3DO soundtrack

The 3DO version of *Super Street Fighter II Turbo* has its own arrangement of the stage themes, in CD quality, each with its fast "near KO" version. If you own the 3DO disc you can hear it in this game too: *F1 → Audio → Import the 3DO soundtrack…*: the image in `disc\3DO` is used, otherwise you pick your 3DO disc image (bin/cue, iso and the other formats of the setup). If `disc\3DO` already holds it at the first setup, it is imported then. In a few seconds 37 tracks are converted into `music\3do`; then choose **3DO** in *Music* and restart. The stages (fast versions included), the intro, the player select, the VS screen, the winner's quote screen and the continue screen use the 3DO music; the title, the endings and the rest keep the CD music. Nothing from the 3DO disc is included in this project.

## Custom Akuma portrait

Put a picture in the `mods` folder (next to `ssf2t.exe`) and Akuma uses it, no tools needed:

* **`mods\akuma_portrait.png`**: the big portrait on the select screen. Any size: it is fitted into 128 × 112 (bottom-centred) and reduced to the 28 colours the game allows. A transparent background works best.
* **`mods\akuma_mug.png`** (optional): the small face under the health bar, which also fills his roster box. 32 × 32, 15 colours. Without it the face is cut from the top of the portrait.

`.jpg`, `.bmp` and `.gif` work too. The pictures are converted when the game starts, from your own files; nothing is added to the game folder.

## Remaster options menu (F1)

F1 (or Back + Start on the pad) opens the **Remaster options menu**, drawn at your screen's resolution. It has six tabs: change tab with **LB / RB** on the pad or **Tab** on the keyboard. The game build in use is shown at the top right.


* **Video** tab: window or fullscreen; **16:9 widescreen in fights** (menus and endings stay 4:3); aspect (4:3, integer-scaled 4:3, stretch); filter (**Sharp**, **Smooth**, **Scanline**, **CRT**); scanline strength; curvature, phosphor mask, glow and vignette for CRT; **vertical sync**

  **Smooth motion.** The game runs at 70 frames per second. Each frame is shown as soon as the game has drawn it, through a flip-model swap chain: on a **G-SYNC / FreeSync** monitor the display then runs at exactly 70 Hz (in the NVIDIA control panel, G-SYNC must be enabled for the mode you use: fullscreen here is a borderless window). On a fixed-refresh monitor 70 frames cannot divide evenly into 60, 144 or 240 Hz: with *Vertical sync* on there is no tearing, with it off you get the lowest delay and some tearing.
* **Artwork** tab: pick an image from the `artwork` folder, choose how it fits, set the game size (to line up with a bezel's window), **move list panels** (off, player 1, player 2), and open the folder
* **Audio** tab: **music** (CD audio, General MIDI, FM OPL2, **3DO**; applied at the next start, MIDI needs the 1.5 or 1.6 patch), music volume, effects volume
* **Cheats** tab: **training** (what the opponent does, Super bars always full), **Akuma shortcut**, **Super characters shortcut**
* **System** tab: **language** (English, Italiano, Português, Español), **boss names** (World, or the original Japanese ones: the boxer is M. Bison, the claw Balrog, the dictator Vega; on the select and VS screens, under the health bar and in the move panels), **skip the GameTek and Eurocom logos** at start (on by default, next start), **Restart the game** (saves like closing, then starts again: useful after changing the music) and **Quit**. The frame limiter is in the Video tab
* **Controls** tab: **rumble** (Xbox pads), **help with the diagonals**, **calibrate the stick**; player 1 and 2 pad, assign the six attacks to any button (A B X Y LB RB LT RT L3 R3)

The language defaults to your Windows language and can be changed from the menu. The setup windows use it too.

### Artwork and bezels
Put images in the `artwork` folder and choose one in the menu. The folder is read again every time the menu opens.
* An **opaque image** (for example a 16:9 picture) is drawn on both sides of the game.
* A **PNG with transparency** (a bezel with a transparent "screen") is drawn **over** the game. If the hole is smaller than the screen, lower *Game size* until it fits. 16:9 bezels made for MAME or RetroArch with a 4:3 screen work. In a 16:9 widescreen fight the bezel steps aside, or it would cover the sides of the stage.

Two original examples are included: `example_cabinet.png` and `example_panels.png`, made for the move list panels (its two frames are exactly where the panels go; colours inspired by the game's artwork, no image from it). No third-party artwork is shipped or downloaded.

**Move list panels.** When there is room at the sides (a 16:9 screen with the game in 4:3), the loader draws two panels for the character of player 1 (or player 2, set in *F1 → Artwork*): tips on the left, Super Combo and special moves on the right. They follow the cursor on the player select screen and stay during the fight, over the artwork too. The text always stays inside its panel (the font gets smaller if needed) on a dark background, so it reads over any bezel. Directions are shown for a player facing right; `[←]` means hold about 2 seconds (charge). They need Direct3D (not the GDI fallback).

## Command line

| Option | Effect |
|---|---|
| `--setup [image or folder]` | run the setup again, optionally without the dialogs |
| `NOSOUND`, `NOSFX`, `NOLEVELSFX` | passed to the game (`NOSOUND` also disables the CD music; `NOLEVELSFX` needs the 1.5 or 1.6 patch) |

---

## Building

You need a 32-bit (i686) MinGW-w64 GCC. The game is a 32-bit program loaded into the loader's own process, so the loader must be 32-bit too. It runs fine on 64-bit Windows.

```sh
# Linux (Debian/Ubuntu)
sudo apt install gcc-mingw-w64-i686 make
make            # -> ssf2t.exe
make dist       # -> dist/ssf2t.zip

# Windows: MSYS2, "MINGW32" shell
pacman -S mingw-w64-i686-gcc make
make CC=gcc
```

GitHub Actions builds every push and attaches `ssf2t.zip` to each release (`.github/workflows/build.yml`).

The only dependencies are Windows system DLLs. Direct3D 11 and the XInput DLL are loaded at run time. Without them the loader falls back to GDI or runs without a gamepad.

## How it works

`ssf2t.exe` does not emulate a PC. It loads the game's original 32-bit executable (`SF2TURBO.EXE`, a Borland DPMI32 program) into a normal Windows process and replaces the DOS hardware the game expects:

| The game expects… | The loader provides… |
|---|---|
| VGA mode 13h, palette ports | Direct3D 11 renderer (GDI fallback) with filters |
| PIT timer, keyboard IRQs | timer and keyboard interrupts delivered to the game's own handlers |
| HMI sound drivers (Sound Blaster, GUS…) | a 16-voice mixer playing the game's own samples |
| MSCDEX + the CD's Red Book audio tracks | a virtual CD drive fed by your disc image |
| DOS keyboard controls | XInput gamepads with remappable buttons |

See **[docs/TECHNICAL.md](docs/TECHNICAL.md)** for the PE loading, interrupt and port emulation, the hooked game functions, the CD archive format (PKWARE DCL streams indexed by `IMAGE.DAT`) and the virtual CD.

## Troubleshooting

* **"Unknown version of SF2TURBO.EXE"**: the executable isn't one of the two supported builds. Check the size and CRC shown against the table above.
* **No music**: the image had no audio tracks (plain ISO or BIN without a cue). Run `ssf2t.exe --setup` with a full image.
* **The game says the CD is missing**: the `cd` folder is missing or empty. Run the setup again.
* Anything else: look at `ssf2t.log`, and attach it if you open an issue.

## Stay updated

New versions are published on the [Releases](../../releases) page. To get notified automatically, add this project to **[KZ Release Tracker](https://github.com/kingpinzero/kz-release-tracker)**: a small portable Windows app, from the same author, that follows the latest release of the projects you care about (GitHub, GitLab, Codeberg, Gitea/Forgejo) and tells you when a new one comes out. No account, no token.

## Thanks

* **Tony Falconeri** and **Luca Panaccione** for testing v1.4 to pieces, and for the logs that tracked down its crashes.
* **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)** (Reddit) for the reports and logs on the secret fight with Akuma and the MIDI music (v1.4.8), and on the hang after the last boss and the silent staff roll (v1.5), and on the widescreen hidden by the bezels (v1.6), and on the crash with the two air fireballs (v1.6.1).
* **[sf2dosdecomp](https://github.com/wootbeer/sf2dosdecomp)**, the decompilation of the DOS *Street Fighter II*, for the idea of the training mode and of the rumble (v1.7).

## More projects by the same author

* **[Pray for Death: Dead Again](https://github.com/kingpinzero/DEADAGAIN)**: the 1996 DOS fighting game, statically recompiled for Windows and Linux
* **[Fightin' Spirit CD32 Remaster](https://github.com/kingpinzero/Fightin-Spirit-Perpetual-Craze)**: Light Shock's Italian cult fighter, native on Windows and Linux
* **[Gekido Collection](https://github.com/kingpinzero/Gekido-Collection)**: *Gekido: Urban Fighters* (PS1) and *Gekido Advance* (GBA), recompiled, with a launcher and extras
* **[TOTO: Prism Arts Rally Collection](https://github.com/kingpinzero/TOTO)**: *Rally de Africa* and *Rally de Europe* (PS1), recompiled for Windows
* **[KZ Release Tracker](https://github.com/kingpinzero/kz-release-tracker)**: a tiny Windows app that follows the latest releases of the projects you care about
* **[Dogana](https://github.com/kingpinzero/Dogana)**: a tiny Windows app that checks a downloaded file before you open it, with VirusTotal and the No-Intro and Redump catalogues

## Legal

This project contains **no part of the game** and does not help you obtain it. It is an independent compatibility layer for people who own the original disc. *Super Street Fighter II Turbo* is © Capcom. The PC version was developed by Eurocom and published by GameTek. All trademarks belong to their owners. This project is not affiliated with or endorsed by any of them.

Licence: MIT (see [LICENSE](LICENSE)). Third-party components are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
