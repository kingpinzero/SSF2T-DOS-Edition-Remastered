# Changelog

## v1.3 (in progress)

* **Official patches applied automatically.** Put the 1.5 and 1.6 patches (free on PCGamingWiki) in a `patches` folder next to `ssf2t.exe`, as `.zip`, `.7z`, self-extracting `.exe` or `PATCH.RTP`. The setup, and every start, applies the ones that fit your files in chain: 1.0 → 1.5 → 1.6. New RTPatch 2.00 reader, byte-identical to the original DOS `PATCH.EXE`.
* **Version 1.5 (US patch) supported**, and the version previously listed as "1.5" is correctly named **1.6** (1.5 + the 1.6 patch).
* **Closing the window saves like "Exit to DOS"**: with the X or Alt+F4 the game's configuration (keys and options changed in its menus) and the high scores are saved.
* **No more Windows "ding"** with Alt + key combinations. Alt+F4 closes the game.
* **Super characters shortcut** (*F1 → Cheats → Super characters*): hold Start on the pad, or Backspace, while selecting, and you get the old "Super" (SSF2) version of that fighter. The loader types the game's own secret code, which otherwise has to be entered in about one second.
* **Move list panels** (*F1 → Artwork → Move list panels*): at the sides of the game, tips on the left and the Super Combo and special moves on the right, for the character of player 1 or 2, in the 4 languages. They follow the cursor on the select screen. The text always stays inside its panel. New example bezel `example_panels.png`, with two frames exactly where the panels go.
* **3DO soundtrack** (*F1 → Audio*): imports the 16 stage themes and their fast versions, the intro, player select, VS, winner's quote and continue music from your own 3DO disc image (Opera file system, SDX2 audio) into `music\3do`; choose *3DO* in *Music*. Stage-to-track map identified by ear.
* **MIDI and FM music** (*F1 → Audio → Music*, with the 1.5 / 1.6 patch): the game's own MIDI soundtrack as **General MIDI** (Windows synthesizer) or **FM** on an emulated OPL2 (emu8950) with the game's instrument banks. The loader plays the HMP files itself, loops included.
* **Smoother picture**: every frame is presented as soon as the game has drawn it (before, the window thread sometimes looked a moment too early: a frame shown twice and the next one skipped, the small hitch testers noticed). Flip-model swap chain, so G-SYNC / FreeSync monitors run at the game's 70 Hz; new *F1 → Video → Vertical sync* option.
* **Original Japanese boss names** (*F1 → System → Boss names*): the boxer is M. Bison, the claw Balrog, the dictator Vega, using the game's own name pictures swapped (select and VS screens, health bar) and in the move panels (Akuma is Gouki there).
* **Skip start logos** (*F1 → System*, on by default): the GameTek and Eurocom films are not played; the game starts from the Capcom screen.
* **Remaster options menu** (F1), redrawn: tabs (Video, Artwork, Audio, Cheats, Controls, System; LB / RB or Tab), drawn at the screen's resolution with embedded fonts (Anton, Barlow, SIL OFL) and the flame gradient of the game's own menus.
* **F1 menu**: *Restart the game* (saves like closing and starts again, e.g. after changing the music) and the game build in use (1.0 / 1.5 / 1.6) at the top right.
* **PlayStation pads**: DualSense and DualShock 4 (and other DirectInput pads) work next to the Xbox ones, with the same button names.
* **Fix for the 1995 music speed-up bug**: when a player gets close to KO the CD switches to the fast part of the stage music; the game never switched back, so the fast music went on into the next rounds. Now each new round starts with the normal music again.


## v1.2

* **Fix: punches and kicks not working** with game version 1.0 (the one the setup installs from the disc). The pause on Start added in v1.1 sent the game its pause code, and with version 1.0 that left the controls broken on many PCs. The pause on Start has been removed: Start works as Enter again, as in v1.0, and the Pause key is no longer passed to the game.
* Fights are always paced at 70 Hz, even with the F1 frame limiter off (version 1.0 has no other wait in its fight loop).
* The Akuma shortcut and the icon from v1.1 are unchanged.

## v1.1

* **Akuma shortcut.** New *F1 → Game → Akuma* option. With the cursor on Ryu, hold **Back** on the pad (or **Tab** on the keyboard) and press Jab to play as Akuma, without entering the secret code. The loader only completes the game's own code, so the result is identical to the original. The default is still the original code.
* ~~Pause on Start~~ (removed in v1.2: it broke the controls with game version 1.0).
* **Icon.** `ssf2t.exe` has its own icon (original artwork) and version information.
* README: a "Secrets of the PC version" section (Akuma, the "Super" characters, colours).
* CI: tagging a version (or publishing a release) builds `ssf2t.zip` and attaches it to the release.

## v1.0

* First public release: native Windows loader for the PC CD-ROM version (1.0 and 1.5), CD soundtrack, Direct3D 11 with CRT filters, artwork and bezels, XInput gamepads, F1 settings menu in four languages, setup from CUE/BIN, MDS/MDF, CCD/IMG, NRG and ISO + audio images, fully portable folder.
