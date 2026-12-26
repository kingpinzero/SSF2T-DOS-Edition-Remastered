![SSF2T DOS Edition Remastered](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/logo.png)

# 🥋 v1.7: the training update

The 1995 game never had a training mode. Now it does, **in its own main menu**.

![TRAINING in the main menu, and a training fight](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/screenshots/training.png)

## 🆕 New

**🥋 TRAINING**, under VS CHALLENGE.
- **You choose everything**: your fighter, your opponent, the stage.
- **No clock, no KO**: time stands still, energy comes back by itself, Super bars are always full.
- **The opponent does what you tell him** (*F1 > Cheats*): stands still, crouches, jumps or **blocks**, high against jumps and low on the ground. Throws still get him!
- **Esc** (Back on the pad) takes you back to the menu.

**🎮 Rumble** for Xbox pads and compatibles: the harder the hit, the more you feel it, with a long one at the KO. *F1 > Controls* turns it off. PlayStation pads do not rumble yet.

> ⚠️ Save states from earlier versions do not load in this one.

🙏 Thanks to **[sf2dosdecomp](https://github.com/wootbeer/sf2dosdecomp)**, which gave us the idea!

# 🩹 v1.6.1

- **Fixed a crash with Shin Akuma's two air fireballs**, when the first one was gone (for example, because it won the round) before the second one left.
- **In 16:9 his purple fireball stays purple** up to the edges of the screen: at the sides it turned blue.

> ⚠️ Save states from earlier versions do not load in this one.

🙏 Thanks to **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)** for the report and the log!

# 🔥 v1.6: the EX update

After Akuma, the widescreen and the save states, the logo has earned two more letters. And your pad has finally learnt to do diagonals.

![The EX logo and the stick calibration](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/screenshots/ex_and_pad.png)

## 🆕 New

**🔥 EX.** Look under the logo, in the menu where you choose the mode.

**🎮 Diagonals that work.** This game is very strict about them, and the way we read the stick made it worse.
- **The stick is read by angle**: diagonals are there even at half travel.
- **Help with the diagonals** (*F1 > Controls*, already on), for sticks and d-pads: if you go from ↓ to → so fast that the ↘ gets lost, it is put back. In our test with Ryu, skipping the diagonal every time, 0 Hadoken out of 16 became 20 out of 21.
- **Calibrate the stick** (*F1 > Controls*, for each player): let go of it, turn it three times, do six quarter circles, and the program adapts to your pad and your hands. Try it on the spot, then save.

## 🩹 Fixed

- **Widescreen with a bezel**: bezels with a 4:3 window covered the new sides of the stage, so 16:9 fights looked like 4:3. Now the bezel steps aside during those fights.

> ⚠️ Save states from v1.5 do not load in this version.

🙏 Thanks again to **[Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)**, who reported the widescreen that would not show up!

# 📺 v1.5: the widescreen update

A 1995 DOS game in real 16:9, a save button, and **two more bugs of the original code gone after 31 years**.

![16:9 widescreen](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/screenshots/widescreen.png)

## 🆕 New

**📺 16:9 widescreen in fights, in all 16 stages.** Turn it on in *F1 > Video*. Nothing is stretched and nothing is cut: the stages were always drawn wider than the screen, and now you see about a third more of them at once. Health bars, portraits and texts are centred, and SUPER COMBO FINISH fills the whole screen. Cammy's stage was the only one too narrow, so its edges carry on for a few mirrored columns. Menus, the map and the endings stay in 4:3.

**💾 Save states.** Freeze the fight and come back to it whenever you like, even after closing the game.

| Key | |
|---|---|
| **F5** | save |
| **F8** | load, from any screen |
| **F6** | next slot (four: it shows who is fighting and when you saved) |

> ⚠️ A save works only with the version of the program that made it. After an update the old ones are refused, with a message.

## 🐞 Bugs of the original 1995 game, fixed

- **The endless final fight.** With Guile, whose ending begins right there in the stage, the game could hang after beating the last boss: M. Bison on the floor, the crowd moving, and nothing else, forever. After a knockout the game waits for texts like "5 HIT COMBO" to disappear; if the victory pose came first, each was waiting for the other. Winning with a Super Combo made it likely.
- **The silent staff roll.** With MIDI or FM music the credits had no sound at all: the game asked the *CD* whether the music was over, and started the piece again 70 times a second.

## 🩹 Our own fixes

- **Raging Demon**: SUPER COMBO FINISH now appears with every knockout, and the wait after it is shorter.

🙏 **Thanks again to [Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)**, whose report and log led to both of the 1995 bugs!

# 👹 v1.4.8: the Akuma update

The biggest update since v1.4. Akuma finally feels at home, the secret final boss works as it should, and **two bugs that had been sleeping in the original code since 1995 are gone**.

## 🆕 New

**👹 Akuma in the grid, VS CHALLENGE included.** His box has left the world map: he now sits right next to M. Bison on the select screen, and beside Guile in VS CHALLENGE, as if he had always been there. No code, no button combination: move the cursor, press a button, both players if you like.

**❓ Random select.** A "?" box on both screens. The portraits spin; press any button and fate picks one of the 16 fighters for you.

**🎨 Twelve outfits.** Until now Akuma had a single set of colours. Now every punch and kick gives him a different gi, and Shin Akuma (hold **Back** while choosing) has six of his own. The same Akuma in the same colour on both sides? Player 2 gets the next one.

| Button | Akuma | Shin Akuma |
|---|---|---|
| Light punch | Black (original) | Purple |
| Medium punch | Light grey | Gold |
| Heavy punch | Red | Red |
| Light kick | Green | Teal |
| Medium kick | Blue | White |
| Heavy kick | Brown | Black |

**🔥 Super Combo on one button.** *F1 > Controls* has a new row for each player: choose any pad button and, with the bar full, that fighter's Super Combo comes out. It works for all 16 fighters, and for Akuma's Raging Demon.

**🕵️ The secret final boss.** Yes, Akuma really can storm in and take M. Bison's place on PC too! His entrance, name, super bar and colours are now those of the original, and *F1 > Cheats > Secret fight with Akuma* offers three choices: **by chance** (the game's own rule), **always**, or **now** (it's your next fight).

> 🔍 **The real rule, read from the game's code.** Forget perfects, high scores and fast clears: on this version it's a draw of lots. Against M. Bison, in a one-player game, the chance is **1 in 2** if you never continued, and every continue makes it smaller.

## 🐞 Bugs of the original 1995 game, fixed

- **The flying Akuma.** The computer's Akuma, facing left, was hurled *backwards* to the edge of the screen by his own Shoryuken. The function that moves him lost the minus sign of the speed: 8 pixels forward became 248 pixels back. The player's Akuma uses another function, written correctly, so only the boss had it.
- **The frozen Akuma.** After an air fireball thrown almost on the ground, he could stay stuck in his falling pose, sliding around until somebody hit or threw him. The move only ends when he *falls* to the ground, and with no speed and no gravity left he never fell. Now he lands at once.

They join the ones fixed earlier: the options screen running too fast, and the "near KO" music carrying over into the next rounds. The files on your disc are never touched: everything is corrected in memory, while the game runs.

## 🩹 Our own fixes

- **🎵 MIDI and FM stage music no longer stops after about a minute.** Nearly every stage had it, M. Bison's after 57 seconds.
- **The secret fight** no longer gets mixed up with a player's Akuma, which broke his entrance.
- **LB + LT for the Super Combo is reliable now**: part of the motion used to get lost.
- **Names under the health bars**: Akuma as player 2 no longer covers player 1's name, and "Shin" appears only for whoever really is Shin.

🙏 **Huge thanks to [Tarakiboyz2079](https://www.reddit.com/user/Tarakiboyz2079/)**, who played run after run, noticed the strange secret fight and the music that stopped, and sent the log that led straight to the cause!

# ✨ v1.4.7

- **Your own Akuma portrait, from a plain picture.** Drop `akuma_portrait.png` in the `mods` folder and it becomes his big select-screen portrait, converted on the fly (fitted, reduced to the game's colours, magenta or checkered backgrounds removed). `akuma_mug.png` is the face under the health bar and in his roster box, with the same frame as the others. Also `.jpg`, `.bmp`, `.gif`.
- **Smoother on Windows.** Every palette change used to cost about 800 trapped instructions: stages with animated palettes, like Balrog's Las Vegas, dropped frames. Palettes are now copied in one go, with about a hundred times fewer exceptions.
- **Staff roll music.** The ending credits play their own piece: CD track 46 (add `track 46 track46.ogg` to `disc.txt`), or `credits.ogg` in `music\custom` or `music\3do`.
- **No more short freezes with OGG/MP3/FLAC CD tracks**: they are decoded in the background.

# 🩹 v1.4.6

- **Akuma's box now uses the game's own art** (his dark silhouette, as in the original) in the box and in the big portrait: the release contains no third-party art. Custom art can still be added through the `mods` folder.

# 🩹 v1.4.5: hotfix

- **The attract demo no longer picks Akuma**: he's a secret character and the demo ended on a black screen.
- **No more ear-splitting noise when entering VS CHALLENGE.**
- **OGG, MP3 and FLAC everywhere**: the virtual CD's tracks (`audio\` + `disc.txt`) and the 3DO soundtrack (`music\3do`) can now be compressed too.

# 🩹 v1.4.4: hotfix

**Fixed: the game stopping with "Fatal Error! Out Of Memory" at the win quotes after a round won with Shin Akuma.** His double air fireball shared its graphics memory with the first fireball, and the game's memory check didn't like it at the end of the round. A full arcade run with Shin Akuma, all the way to the credits and the high-score table, now goes through clean.

# 🩹 v1.4.3: hotfix

**Fixed: the crash right after a Shun Goku Satsu hit** (the game put back a screen area it had never saved). This one was a nasty, timing-dependent bug that never showed up here.

🙏 **A huge thank you to Tony Falconeri and Luca Panaccione.** They hammered the Raging Demon over and over, found every crash, sent the logs that pointed straight at the cause, and tested each fix within minutes. v1.4.1, v1.4.2 and v1.4.3 exist because of them: without their patience this bug would still be here. Grazie ragazzi!

# 🩹 v1.4.2: hotfix

**Fixed: choosing Akuma with any button other than Jab** garbled his VS portrait and his colours, then crashed the game. The other buttons pick a fighter's alternative colours, and Akuma has only one set: now he always gets it, whatever button chooses him (v1.4.1 fixed only half of it: the game keeps the choice in two places). Thanks to the testers who found it, **Tony Falconeri** and **Luca Panaccione**!

**Also fixed:** a random crash before the select screen (the loader could touch a memory page it guards itself while looking for the select screen's cursor table).

Everything below is the v1.4 update.

---

# 🔥 v1.4: THE AKUMA UPDATE 🔥

**SSF2T DOS Edition Remastered**: the PC CD-ROM version of *Super Street Fighter II Turbo* (Eurocom / GameTek, 1995) running natively on modern Windows. This one is **huge**.

![Akuma in the roster](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/screenshots/akuma_select.png)

### 👹 Akuma, finally where he belongs
- **His own box on the select screen**: Up from the top row and he is yours. No secret code, no shortcut. Purists can switch it off (*F1 → Cheats → Akuma box*).
- **💀 Shun Goku Satsu, done right**: white screen, flashing hits, the opponent goes down. A knockout brings **SUPER COMBO FINISH** with its bonus and the **天** kanji behind the fighters, as on the Dreamcast, and then Akuma turns his back and strikes **his 天 pose**. Every single time. No more crash.
- **💬 Win quotes**: a random one at every win, in the game's own font. Bring your own in `mods\akuma_quotes.txt`.

### 🟣 Shin Akuma
Hold **Back** (or Tab) while choosing Akuma:
- **purple gi** and **purple fireballs**
- **two fireballs in the air**, made by the game's own projectile routine
- **more damage**, a **faster stance and walk**
- **Shin Gouki** / **Gouki** with the Japanese names

### 🎯 Controls
- **Shoulder buttons** (*F1 → Controls*): LB / L1 and LT / L2 can be any button, or Jab+Strong+Fierce / Short+Forward+Roundhouse.
- **Super Combo hotkey**: **LB + LT** fires the Super Combo of *any* fighter.

### 💿 A brand new installer
![The new installer](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/screenshots/installer.png)

- Drawn in the style of the game, with the **new logo**.
- Pick your **disc image** or drag it onto the window, add the **official patches** (also by dragging), choose **where to install**, tick the **desktop shortcut**.
- **Box, disc and manual**: front cover, back cover, disc and manual (PDF or pictures, even of another version), with **MobyGames** and **LaunchBox** buttons to find them.
- **Version 1.6 is required now**, and the installer makes sure you get there: an older installation opens it and the patches are applied.

### 🖼️ EXTRA tab (F1)
Your covers, disc and manual as **thumbnails**, **full screen** and **zoom**, with pad or keyboard. Scanned **PDF manuals are split into pages by themselves**, JPEG 2000 pages included. Put the pictures in the `extra` folder, or let the installer do it.

### ⚡ And more
- **Steadier fights** at every turbo speed: no more double waits between the game and the loader.
- The **new logo** at the top of the F1 menu.

### How to play
1. Download **`ssf2t.zip`** below and extract it anywhere.
2. Put the official **1.5 and 1.6 patches** (free on [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Super_Street_Fighter_II_Turbo)) in a `patches` folder, or drag them onto the installer.
3. Run `ssf2t.exe`, choose your disc image, press **Install**, then **Play**. **F1** (or Back + Start on the pad) opens the Remaster options menu.

**Upgrading?** Replace `ssf2t.exe`. If your game is not at 1.6 yet, the installer opens and applies the patches from your `patches` folder.

No game files are included: you need your own copy of the original CD. No scans are included either: the EXTRA tab shows the ones you provide.

