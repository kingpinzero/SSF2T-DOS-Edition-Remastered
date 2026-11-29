# Changelog

## v1.1

* **Akuma shortcut.** New *F1 → Game → Akuma* option. With the cursor on Ryu, hold **Back** on the pad (or **Tab** on the keyboard) and press Jab to play as Akuma, without entering the secret code. The loader only completes the game's own code, so the result is identical to the original. The default is still the original code.
* **Pause.** The **Pause** key works again: Windows reported it as NumLock, so the game never saw it. The pad's **Start** button now pauses and resumes a fight too, and still works as Enter in the menus.
* **Icon.** `ssf2t.exe` has its own icon (original artwork) and version information.
* README: a "Secrets of the PC version" section (Akuma, the "Super" characters, colours).
* CI: tagging a version (or publishing a release) builds `ssf2t.zip` and attaches it to the release.

## v1.0

* First public release: native Windows loader for the PC CD-ROM version (1.0 and 1.5), CD soundtrack, Direct3D 11 with CRT filters, artwork and bezels, XInput gamepads, F1 settings menu in four languages, setup from CUE/BIN, MDS/MDF, CCD/IMG, NRG and ISO + audio images, fully portable folder.
