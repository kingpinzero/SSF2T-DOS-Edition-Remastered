# Changelog

## v1.2

* **Fix: punches and kicks that stopped working** with game version 1.0 (the one the setup installs from the disc). Since v1.1 Start sent the Pause key everywhere: outside fights the pause stayed pending, and a pause taken at the wrong moment left the fight half-stopped (dead buttons, stage sounds stuck). Now the loader uses the game's own pause flag: Start (or the Pause key) pauses only a fight on screen and always resumes a paused one; elsewhere it is just Enter. A pause that no fight takes is withdrawn, and a fight that keeps running while flagged as paused is resumed automatically.
* **PAUSED box** on screen while a fight is paused (the original game shows nothing).
* Fights are always paced at 70 Hz, even with the F1 frame limiter off: version 1.0 has no other wait in its fight loop.

## v1.1

* **Akuma shortcut.** New *F1 → Game → Akuma* option. With the cursor on Ryu, hold **Back** on the pad (or **Tab** on the keyboard) and press Jab to play as Akuma, without entering the secret code. The loader only completes the game's own code, so the result is identical to the original. The default is still the original code.
* **Pause.** The **Pause** key works again: Windows reported it as NumLock, so the game never saw it. The pad's **Start** button now pauses and resumes a fight too, and still works as Enter in the menus.
* **Icon.** `ssf2t.exe` has its own icon (original artwork) and version information.
* README: a "Secrets of the PC version" section (Akuma, the "Super" characters, colours).
* CI: tagging a version (or publishing a release) builds `ssf2t.zip` and attaches it to the release.

## v1.0

* First public release: native Windows loader for the PC CD-ROM version (1.0 and 1.5), CD soundtrack, Direct3D 11 with CRT filters, artwork and bezels, XInput gamepads, F1 settings menu in four languages, setup from CUE/BIN, MDS/MDF, CCD/IMG, NRG and ISO + audio images, fully portable folder.
