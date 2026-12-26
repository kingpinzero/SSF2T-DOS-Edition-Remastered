# Changelog

## v1.7

* **TRAINING, in the game's main menu**, under VS CHALLENGE (game 1.6). Player 1 chooses both fighters and the stage; the HANDICAP screen is skipped. In the fight the clock stands still (the game had its own ∞ sign for it), lost energy comes back after a moment, and nobody is knocked out. Esc (Back on the pad) goes back to the menu, on the TRAINING line.
* **F1 > Cheats > Training**: what the opponent does (stands still, crouches, jumps, or blocks: high against jumps, low otherwise; throws still get him), and Super bars always full (on by default). A second pad, if there is one, moves him.
* **Rumble** for Xbox pads and compatibles (F1 > Controls, on by default): the harder the hit, the stronger and longer, with a long one at the knockout; who hits feels about a third of it. Not for DirectInput pads (PlayStation).

The idea of both comes from **[sf2dosdecomp](https://github.com/wootbeer/sf2dosdecomp)**, the decompilation of the DOS *Street Fighter II*.

## v1.6.1

* **Fix, ours: the game could crash with Shin Akuma's two air fireballs.** The second one took its pictures from the first; if the first was already gone, for example because it had just won the round, there were none to take. Now they come from the first one's own slot, and no second fireball is thrown once the round is decided.
* **Fix, ours: in 16:9 Shin Akuma's purple fireball turned blue at the sides**, outside the 4:3 area. (With a fireball of each player on screen both stay blue: they share the same colours.)

Thanks to **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)** (Reddit) for the report and the log with the exact point of the crash.

## v1.6

* **EX under the logo**, in the menu where the mode is chosen: original lettering in the logo's colours (`tools/make_ex.py`). The title screen is unchanged.
* **Diagonals on the stick.** The stick was read one axis at a time, so its dead zone was a square and at half travel no diagonal existed. Now the dead zone is a circle and the direction is the angle.
* **F1 > Controls > Calibrate the stick**, for each player: let go of it, turn it around three times, do six quarter circles. The loader works out the centre, the reach, the dead zone and how wide a diagonal has to be, then shows the directions the game would get before saving them. "Restore default buttons" also resets it.
* **F1 > Controls > Help with the diagonals** (on by default), for sticks and d-pads: the game looks at the controls 60 times a second, and a diagonal crossed quickly could fall between two looks. A direction now stays for at least one look, a diagonal for two, and a jump from down to forward passes through the diagonal in between. With Ryu and a motion that skips the diagonal, 0 Hadoken out of 16 without it, 20 out of 21 with it. Quick motions can be delayed by a few hundredths of a second.
* **Fix: with a bezel that has a 4:3 window, the 16:9 fights looked like 4:3**: the bezel was drawn over the new sides. It now steps aside during widescreen fights, and the game size chosen for it too, and comes back in the menus.

Thanks once more to **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)** (Reddit), whose report on the widescreen led to the bezels.

## v1.5

* **16:9 widescreen in fights, in all 16 stages** (F1 > Video > "16:9 widescreen in fights", off by default). Nothing is stretched or cropped: the game draws each stage in a scene wider than the screen (384 to 640 pixels) and shows 320 columns of it, and the loader shows 426. Health bars, names and texts are centred, SUPER COMBO FINISH fills the screen too. Cammy's stage is only 384 pixels wide: its edges go on mirrored for a few columns. Menus, maps and endings stay 4:3. Game 1.6.
* **Save states**: F5 saves the fight, F8 loads it, F6 changes slot (four, showing who is fighting and when it was saved). They are files in the `saves` folder, about 7-9 MB each, and can be loaded after closing the game, from any screen. A save works only with the version of the program that made it; any other says so and leaves it alone.
* **Fix, a bug of the original game: it could hang after the last fight** when the winner's ending begins in the stage, as Guile's does. After the KO the game waits for the hit messages ("5 HIT COMBO") to go, but never leaves that loop if the winner's pose has already asked for the final scene. Winning by Super Combo made it likely.
* **Fix, another bug of the original game: the staff roll was silent with MIDI and FM music.** The game asked the CD whether the music was over even with MIDI music, and so started the piece again at every picture.
* **Raging Demon**: SUPER COMBO FINISH now comes with every knockout (it was missing at times), and the wait after it is about two seconds shorter.
* `ssf2t.log` also records when the game stops the CD music or turns its volume to zero.
* The game's memory and stack are now at fixed addresses, and `ssf2t.exe` is linked without ASLR: the saves on disk need it.

Thanks again to the tester **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)** (Reddit) for the report and the log of the hang and of the silent staff roll.

## v1.4.8

* **One-button Super Combo**: F1 > Controls has a "Super Combo (one button)" row for each player; any pad button. With the bar full the loader marks the fighter's own Super Combo motion as done and presses the button, so nothing has to be typed or charged. LB + LT now works the same way. (Before, the motion was typed through the keyboard queue, which lost parts of it.) Game 1.6; Akuma's is still the Raging Demon.
* **The game's secret fight with Akuma** (he takes M. Bison's place in the last fight) is left as in the original: his entrance, name, super bar and colours. The loader took him for a player's Akuma, and the guard for the demo could undo his entrance.
* **F1 > Cheats > Secret fight with Akuma**: by chance (the game's own rule), always, or now (the next fight). The rule, read from the code: with one player against M. Bison the chance is 1 in (counter + 2); the counter starts at 10, drops by one for each win and rises by five for each continue, so it is 1 in 2 without continues. Perfects, score and time do not count.
* **Fix, a bug of the original game: the computer's Akuma no longer jumps backwards during his special moves.** Facing left, his Shoryuken shot him back to the edge of the screen: the function that moves him lost the sign of the speed, so 8 pixels forward became 248 backwards. The player's Akuma never had it.
* **Fix, another bug of the original game: the computer's Akuma no longer stays stuck in his falling pose** after an air fireball thrown almost on the ground, with no speed and no gravity left: he lands at once.
* **Akuma's box joins the grid, in VS CHALLENGE too**: right of M. Bison on the arcade select screen, in the free corner right of Guile in VS. No more button combination needed to play him there.
* **"?" box**: left of Ken (in VS, left of Ryu). The portraits spin; any button takes one of the 16 fighters at random.
* **Akuma has six colours and Shin Akuma six more**, picked with the button like everybody else's: black, light grey, red, green, blue, brown; purple, gold, red, teal, white, black. With the same Akuma in the same colour on both sides, player 2 gets the next one.
* **Fix: with Akuma as player 2 his name was drawn over player 1's**, and with one Akuma and one Shin Akuma both names said Shin.
* **Fix: the stage music stopped after about a minute with General MIDI and FM** (57 seconds in M. Bison's stage). When a piece's last note ended a moment before its repeat mark, the loader took the piece for finished; it now repeats from the right point.
* **Fix: LB + LT (Super Combo)** no longer loses part of the motion (see the one-button Super Combo).
* README: the bugs of the original 1995 game that the loader fixes, in one list.

Huge thanks to the tester **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)** (Reddit) for the reports on the secret fight and the MIDI music, and for the logs.

## v1.4.7

* **Custom Akuma portrait from a plain picture** (an opaque picture's flat or checkered key background, e.g. magenta, becomes transparent; the face gets the frame and blue of the game's own): `mods\akuma_portrait.png` becomes his big select-screen portrait (fitted into 128 × 112, reduced to the 28 colours his palette has free) and `mods\akuma_mug.png` the face under the health bar and in his roster box (cut from the portrait when missing). Also `.jpg`, `.bmp`, `.gif`.
* **Staff roll music**: during the ending credits the game plays CD track 46 (when `disc.txt` lists it) instead of the title's track 45; with the custom or 3DO soundtrack, `credits.*` (or `track46.*`) from `music\custom` or `music\3do`, looped.
* **Smoother on Windows: palette uploads no longer trap.** The game sent each palette as 768 single writes to the VGA port, each one a trapped instruction (about 800 exceptions per palette): stages that change palette every frame dropped frames. The two upload loops now copy the colours directly; exceptions per minute fell about a hundredfold.
* **Fix: short freezes with compressed CD tracks.** OGG/MP3/FLAC tracks of the virtual CD were decoded whole when they started, with the game waiting; they are now decoded in the background.

## v1.4.6

* **No third-party art in the exe any more.** The custom Akuma select-screen art built in since v1.4 was taken out. Akuma's box and big portrait show the game's own dark silhouette again. Any art put in the `mods` folder (e.g. `mods\playsele\akuma1.spr`, `mods\misc\mugs\akumug.pic`) is still used.

## v1.4.5

* **Fix: the attract demo no longer picks Akuma.** The demo's computer could move the cursor into Akuma's box; Akuma has no stage of his own on the disc, so the game stopped with "Unable to Open File" and a black screen. When the cursor enters the box without anyone pressing a key, it goes back.
* **Fix: a very loud burst of noise when entering VS CHALLENGE.** The sound mixer played effects straight from the game's memory; when a screen loads its new effects over the old ones, a sound still playing went on with the new data as full-volume noise. Every effect is now copied when it starts.
* **OGG, MP3 and FLAC** are now played also as the virtual CD's tracks (`audio\` + `disc.txt`) and as the 3DO soundtrack (`music\3do`), not only as the custom soundtrack. A compressed CD track is decoded when it starts.

## v1.4.4

* **Fix: "Fatal Error! Out Of Memory" at the win quotes after a round won with Shin Akuma.** His second air fireball borrowed the first one's picture buffers, so at the end of the round the game freed those twice and never freed the second fireball's own, and its memory check stopped the game. The second fireball now gives its own buffers back before the game frees them. Should the game ever try to free a block it never allocated again, the loader leaves it alone and logs it instead of letting the game stop.
* A full arcade run with Shin Akuma, credits and high-score entry included, now completes.

## v1.4.3

* **Fix: crash right after a Shun Goku Satsu (Raging Demon) hit**, reported by the testers (game address 0x156125). Akuma's teleport and Raging Demon start the game's super effects without its own "in super" state, and the game could then put back a screen rectangle it had never saved, copying to a garbage address. The loader now does that copy itself and skips a rectangle whose destination is not valid memory.

Huge thanks to the testers **Tony Falconeri** and **Luca Panaccione**, who found it, sent the logs and tested every fix.

## v1.4.2

Thanks to the testers **Tony Falconeri** and **Luca Panaccione**.

* **Fix, for real this time: Akuma chosen with any button other than Jab.** v1.4.1 corrected only the fighter's own copy of the colour; the game keeps the choice in its select-screen colour word too (also changed by the "Super" code presses after a choice) and copies it back when the fight starts, so the VS portrait could still come out garbled and the game crash. Now that word is held at Jab's colour while Akuma is chosen.
* **Fix: a random crash before the select screen.** While looking for the select screen's cursor table the loader could touch the page of the game's timer counters, which it guards on its own, and crash. That page is now stepped over.

## v1.4.1

* **Fix: choosing Akuma with any button other than Jab** garbled his VS portrait and his colours, then crashed the game. The other buttons pick a fighter's alternative colours, and Akuma has only one set: now he always gets it, whatever button chooses him.

## v1.4

* **Game version 1.6 required.** The remaster now supports only 1.6 (the US CD + the official 1.5 and 1.6 patches, free on PCGamingWiki). An older installation opens the installer, which applies the patches.
* **New installer**: one page drawn in the style of the game, with the new project logo. Choose the disc image or a folder with the game installed (also by dragging it onto the window), add the patches (also by dragging), choose **where to install it**, optional **desktop shortcut**. It does not finish until the game is at 1.6.
* **EXTRA tab** (*F1*): the box, the disc and the manual, as thumbnails and full screen with zoom (pad or keyboard). Pictures from the `extra` folder next to `ssf2t.exe` (PNG, JPG, or a scanned manual in PDF, JPEG or JPEG 2000 pages: they are extracted by themselves); the installer copies them too (point 4: front cover, back cover, disc, manual; MobyGames and LaunchBox buttons). None are included.
* **The new logo** at the top of the F1 menu too.
* **Akuma in the roster** (*F1 → Cheats → Akuma box*, on by default): his own box on the select screen, reached with Up from the top row. Turn it off for the classic experience; the secret code and the shortcut still work.
* **Shun Goku Satsu (Raging Demon) redone**: no more crash; the game stands still behind the white screen with the hits; the opponent is knocked down; **SUPER COMBO FINISH** with its bonus when it knocks out, with the 天 kanji behind the fighters as on the Dreamcast; afterwards Akuma always strikes his 天 pose, his back turned.
* **Akuma's win quotes**: a random one at every win, in the game's own font. Your own in `mods\akuma_quotes.txt`.
* **Shin Akuma** (Back / Tab held while choosing Akuma): purple gi, purple fireballs, more damage, **two air fireballs** (made by the game's own projectile routine), faster stance and walk. "Shin Gouki" / "Gouki" with the Japanese names.
* **Shoulder buttons** (*F1 → Controls*): LB / L1 and LT / L2 can be any button or Jab+Strong+Fierce / Short+Forward+Roundhouse. **Super Combo hotkey**: LB + LT starts the fighter's Super Combo (Akuma's Raging Demon).
* **Fight pacing**: the loader no longer adds its own wait when the game already waited; steadier fights at every turbo speed.

## v1.3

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
