# Phases 11 to 16: from a program that runs to one that is used

What is told here was done on two SNES games. None of it depends on the console, except where a line says so.

Every phase here keeps one rule: **parity mode stays exactly the original.** Whatever is added is off there, and lockstep is run again after each phase.

---
## Phase 11: the front end
**Entry:** lockstep passes, sound works. SDL2 was used in both projects.

- **First start:** ask for the ROM, check its SHA-1 (with and without the 16 header bytes, since headers differ), say in a sentence what is wrong if it is refused.
- **Menu** that works with keys, mouse and controller alone. All keys and buttons can be changed. Settings in a plain text file.
- **Input:** read at the last moment before the logic. A press shorter than a frame must still count. Take care of sticks that flicker between two directions, unplugged controllers, a window that loses
  the focus while a button is held.
- **For pinball:** flippers on keys that lie well under both hands and on the shoulder buttons; every frame of delay is felt. Measure the way from key to picture before you add anything to it.
- **Pace** comes from a clock at the console's rate (NTSC NES: about 60.0988 pictures a second), not from the display.
- **The player's files**: write to a new name, flush, then rename. Never overwrite a good save with a failed one. Ask before what cannot be undone.
- **Make it testable:** the window program takes a script of actions from the environment and prints what it tells the player; SDL's offscreen and dummy drivers run it without a display.

**Exit check:** scripted tests pass for first start, wrong ROM, each menu page, each setting surviving a restart, saving when the program is killed at any moment. Pictures of
all pages are made at a small and a large window, and *looked at*.

Not covered by that: a real controller, real displays, sound by ear. Ask the user to play; list what they tried.

---
## Phase 12: saved states and rewind
**Entry:** the C keeps no state of its own; the host's memory is in one place.

- **A state is taken only at safe moments**: where the game waits for the next frame.
- **Translated code** holds nothing on the C stack there, so a state is CPU, console, mapper and sound. Loading jumps back into the dispatcher.
- **Hand-written C waiting in nested calls** does have a stack, and stack bytes mean nothing to another build. What worked: *resume points*, loops where nothing lives in local variables; for all other places keep
  the memory of the last resume point and the inputs since, and run the logic again when loading. It must arrive at exactly the stored memory, or the state is refused.
- **Rewind:** the newest state whole, and for each frame the difference to the one before (XOR, run lengths). 2 to 4 KB a frame in both SNES projects; the NES has far less memory.
- File: magic, version, checksum, fixed-width little-endian fields. Refuse damaged and foreign files with a sentence and leave the running game alone.
- Battery memory is the player's: loading an old state must not wipe out a newer save.

**Exit check:** save at many random moments of every scenario, load in a *new process*, play on with the same input: memory, picture and sound of every frame equal the uninterrupted run. Rewind 100 frames
again and again: the same. Files that were cut or changed never crash the program (with sanitizers). States cross between compilers and systems.

---
## Phase 13: Original and Enhanced
**Entry:** the user has said what they want. A design first, then code: a table of each difference, what the player gets, and where it is made.

The rule in both projects: **Enhanced does not change the game's logic or memory.** Recordings and saved states then work in both styles, and lockstep stays meaningful. It may draw more, show a finished picture
sooner, load a state.

**For this game: nothing in Enhanced may touch the ball.** No smoother movement between frames that shows the ball where the game does not have it at a hit, no other rate, no "fairer" collision. If the user wants
such a thing, it is a third style with a name of its own, whose recordings do not mix with the others.

What was done there: a wide view, no sprite limit, steady picture instead of flicker, one frame less delay, retry, rewind, fast forward, no lag, instant loading, hidden values shown, saving by itself.

Ideas that suit pinball, for the user to judge: the whole table in one tall picture, the last ball again, rumble at a hit, high scores that stay.

What was built and thrown out, because the user disliked it or it was worse on a real display:
- **Running faster through waiting times**: the music stopped each time.
- **Showing each picture several times on a 240 Hz display**: pictures came late, sound had gaps. Offscreen tests had passed.

So: one feature at a time, a setting for each, and the user tries it before the next one. **Do not add improvements nobody asked for**, least of all to timing. Record rejected ideas with the reason in
`docs/DECISIONS.md`.

A good start for ideas: read-only audits by three or four agents, each with another part (flow, controls, menus, picture and sound); see [briefs.md](briefs.md#audit).

**Exit check:** the same buttons leave the same memory in both styles, at every width; lockstep passes; each feature has its own test and can be switched off.

---
## Phase 14: assets as files, mods, an editor
**Entry:** the format of each asset is documented and the user wants it.

1. **Catalogue**: every ROM range the C reads as data, with kind and size, made by a tool. Test: a build that watches each read of ROM and stops outside the catalogue.
2. **Import once**: after the first start the program runs without the ROM. Prove it in an empty folder with the ROM hidden.
3. **Export** to ordinary formats: PNG with palette (four colours for each 16x16 pixels of background), WAV for DMC samples, JSON for songs and tables, maps for the editor Tiled. **Build** them back.
4. The round trip without any edit must give the same data. If something differs, say what and why it cannot matter.
5. Check every file as if a stranger had made it: sizes, tiles in a bank, colours in a palette, counts. Refuse with file name and reason. The original's code trusts its data and will hang or overwrite memory.

Tables that steer the program (addresses, jump tables) are not assets. Check them by checksum, but look at which ones block harmless edits.

**Mods and a level editor** were being worked on in one of the SNES projects when this was written; they are not in the commit it was checked against. What can be said so far: a mod as a folder that holds only the changed
files is simple to pass on and to switch off, and a level editor needs an "is this playable" check and a try-it button inside the engine. Random edits found faults that tests by hand had missed: let a script edit at random,
then load and play every result.

**Exit check:** import, export, build, import: identical; runs from the files equal runs from the ROM, in every scenario; damaged files are refused; random edits never crash or hang.

---
## Phase 15: packages, Windows
**Entry:** `make test-long` passes.

- **Windows:** MinGW-w64 and a static SDL2 give one exe. Works without root: unpack compiler and SDL2 into `build/`.
- **Linux:** a program linked on a new system does not start on an old one. Look at the glibc versions it asks for (`objdump -T`) and set a limit; see `packaging/linux/old_glibc.c` in the public repo.
- Build with gcc, clang, unsigned `char`, sanitizers and MinGW. Same keys, same memory, picture and sound.
- A package contains the program, a README for players and the licences of other people's code. Nothing else: check against a list of allowed files.

**Exit check:** a script makes the packages and refuses if: a file is not on the list; 32 bytes in a row of any file are also in the ROM (blank and regular runs aside); a path of this computer is inside; a
library is needed that a normal system lacks. Then it unpacks each package into a folder whose name has a space and an accent, imports a ROM and plays. Windows under Wine is a test, but **not** a test on Windows; say
which was done.

Packages go stale with each change in the source. Make them last, and compare the newest source file's time with theirs.

---
## Phase 16: publishing
**Entry:** the user asks for it, now. Ask for: account, public or private, licence, name for the commits.

1. Set the commit name and address for this repository only; the host's no-reply address keeps the private one out.
2. Look at what would be uploaded: `git ls-files`, all of it. No `.nes` file, no `src/bank*.s`, no captures, recordings, pictures of the game, packed files.
3. Run the same 32-byte comparison with the ROM over all tracked files (`packaging/rom_check.py`). Search for the home folder's path, the user name, addresses, keys. Search the **whole history**, not
   only the last commit: `git log -p`, `git log --format='%an %ae'`. If the history is not clean, start a new repository from the clean tree.
4. A README for strangers: what it is, that they need their own ROM and which one (SHA-1), how to build, how it was verified, what is untested, licence, that the game belongs to its makers.
5. Show the user the list and the README. Push after their yes. Then clone it into an empty folder and build it there.

**Exit check:** a fresh clone builds without a ROM; both searches find nothing; the README's commands were run as written.

Later pushes need a new yes.
