# Adding another build of SF2TURBO.EXE

The loader needs about 40 addresses per build: the functions it hooks and the variables it reads. They live in the `GAMEVER` table in `src/versions.h`.

1. Get the size and CRC32 of the new executable. The loader prints them when it rejects an unknown build.
2. Run the porting tool against a supported build:

   ```sh
   python tools/port_addresses.py SF2TURBO_15.EXE SF2TURBO_NEW.EXE tools/addresses_1.5.txt
   ```

   The tool matches functions by their first bytes, treating relocated values and `call`/`jmp`/`jcc` displacements as wildcards, and confirms them by voting on their call sites. Variables are matched through the instructions that reference them. It prints a ready-to-paste C entry.
3. **Check every entry that has few confirmations.** Variables found through a single instruction were wrong more than once while porting 1.0. Useful anchors:
   * the IRQ1 handler stores the key state through a pointer to `key_state` and translates scancodes with `kbd_table`
   * `snd_play` tests `sfx_enabled` first and stores the voice handle in `snd_handle`
   * `menu_key` is called by the menu direction routine and scans `key_state`
4. Set `snd_init_returns_int` to match the init routine (1.5 returns 0 for "ok", while 1.0's routine is `void`).
5. Test the whole flow: intro, menus (OPTIONS too), a fight with effects and CD music, the F1 menu, and the gamepad.
