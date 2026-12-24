![SSF2T DOS Edition Remastered](https://raw.githubusercontent.com/kingpinzero/ssf2t-dos-edition-remastered/main/docs/logo.png)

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

