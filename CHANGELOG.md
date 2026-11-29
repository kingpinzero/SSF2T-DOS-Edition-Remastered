# Changelog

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
