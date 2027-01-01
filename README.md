# Quake for Tanmatsu

Quake (1996) on the [Tanmatsu](https://tanmatsu.cloud) and the Konsool, the
ESP32-P4 badges of badge.team: the software renderer at 400x240, scaled to the
800x480 panel, with sound and the CD music.

The engine is Espressif's [esp32-quake](https://github.com/espressif/esp32-quake)
(id Software's Quake as [quakegeneric](https://github.com/erysdren/quakegeneric)),
as an unchanged git submodule. This repository adds the badge's platform layer
in `components/quake/port/`.

Status: version 0.1.0 plays on a Tanmatsu, 26.8 fps in `timedemo demo1`, and is
in the badge's app repository. Version 0.2.0 adds the USB gamepad
(`CHANGELOG.md`); its author played it on the badge with a real one.

## Game data

Bring your own: the app has no game data. On the SD card, in the folder
`/quake`:

| Path | What |
|---|---|
| `id1/pak0.pak`, `id1/pak1.pak` | Quake (Steam, GOG or the CD). `pak0.pak` alone is the shareware version. |
| `id1/music/track02.ogg` to `track11.ogg` | The music, optional |
| `hipnotic/pak0.pak` | Mission pack 1: Scourge of Armagon, optional |
| `rogue/pak0.pak` | Mission pack 2: Dissolution of Eternity, optional |

With a mission pack on the card, the app asks which game to start.

The music of the 2021 re-release (`rerelease/id1/music`) is up to 15 MB a
track, too large for the badge's memory next to the game. Make it smaller
with ffmpeg:

```
tools/music.sh ~/.local/share/Steam/steamapps/common/Quake/rerelease/id1/music /path/to/card/quake/id1/music
```

The mission packs' music goes the same way into `hipnotic/music` and
`rogue/music`.

## Keys, gamepad and mouse

A USB keyboard, a USB mouse and a USB gamepad in the USB-A port work, also
when you plug them in during the game. Each part of the game works with the
badge's keys alone and with the gamepad alone.

| | Badge or USB keyboard | USB gamepad | USB mouse |
|---|---|---|---|
| Walk | Arrow up, down | Left stick | Right button forward |
| Step aside | `,` and `.`, or right space (Alt) with an arrow | Left stick | |
| Turn, look | Arrow left, right; Fn + up, down | Right stick | Move |
| Centre the view | Fn + right (End) | R3 | |
| Fire | Left space (Ctrl) | R2 | Left button |
| Jump, swim up | Middle space | A or L2 | |
| Swim down | `c` | B | |
| Run | Shift | Push the stick to its end | |
| Next weapon | `/` | R1 | |
| Weapon before | | L1 | |
| One weapon | `1` to `8` | X axe, up rocket launcher, down super nailgun, left super shotgun, right thunderbolt | |
| Score | Tab | Back or Y | |
| Menu | Esc | Start | |
| In a menu: choose, change | Arrow keys | D-pad or left stick | |
| In a menu: yes | Enter, `y` at a question | A | |
| In a menu: back, no | Esc, `n` at a question | B | |
| In a menu: clear a key | Backspace | X | |

The gamepad's names are those of an Xbox pad: A is the lowest of the four
buttons. Every key and button can be changed in **Options**, **Customize
controls**; the game calls the pad's buttons JOY1 to JOY4 and AUX1 to AUX11
there. Settings of version 0.1.0 stay as they are: the gamepad's buttons are
added when a gamepad is there for the first time. **Invert mouse** is for the right stick too.

Only on the badge:

| Key | What |
|---|---|
| Fn + F1 to F6 | F7 to F12 |
| Fn + F | Frame rate on or off |
| Backquote | Console |
| Volume keys | Speaker volume; the game starts at the volume of the launcher |
| Power button | Save the settings and go back to the launcher |

## Building

```
make build DEVICE=tanmatsu           # debug build: log in /quake/log.txt
make build DEVICE=tanmatsu RELEASE=1 # release build
make install DEVICE=tanmatsu         # upload over badgelink
make run DEVICE=tanmatsu
```

Get the submodules first: `git submodule update --init --recursive`. The app
is built with ESP-IDF v6.1.1.

After a crash, or when the game hangs for a minute, the next start writes
`/quake/crash.txt` on the card. Please add it to a bug report.

`tools/host/run.sh` builds the game for a PC and plays a script with a
made-up gamepad; a debug build on the badge plays the same scripts from
`/quake/autorun.txt`. `components/quake/port/autorun.h` has the commands.

## Licence

GPL-3.0-or-later as a whole; the engine is GPL-2.0-or-later. See `LICENSE`
and `REUSE.toml`. Quake is a trademark of id Software; this is not an
official product.
