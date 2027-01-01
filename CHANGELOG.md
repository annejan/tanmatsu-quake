# Changelog

## 0.2.1 (1 January 2027)

- With a Stadia controller each trigger does one thing only: R2 fires and L2 jumps. In 0.2.0 each of the two did both.

## 0.2.0 (1 January 2027)

- A USB gamepad plays the whole game: the left stick walks, the right stick looks, R2 fires, and all menus and questions work with it. The
  table is in `README.md`. Settings of 0.1.0 stay as they are, and the gamepad's buttons are added to them.
- "Are you sure you want to start a new game?" takes its answer. In 0.1.0 the game stopped there, and only the power button helped.
- The sound starts at the volume that you set in the launcher. The volume keys change it until you leave the game, as before.
- A game that hangs for a minute goes back to the launcher. The next start writes what is known about that, or about a crash, to
  `/quake/crash.txt`.
- The buffers of the SD card are in the large memory, which prevents read errors (0x106) on some starts.
- The app uses the common code of the badge's ports (`port-kit`) for USB and for the crash report, and is built with ESP-IDF v6.1.1.

## 0.1.0

- The first version: Quake and both mission packs, with sound and CD music; keyboard and USB mouse.
