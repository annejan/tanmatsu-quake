# Quake for Tanmatsu

Quake (1996) on the [Tanmatsu](https://tanmatsu.cloud) and the Konsool, the
ESP32-P4 badges of badge.team: the software renderer at 400x240, scaled to the
800x480 panel, with sound and the CD music.

The engine is Espressif's [esp32-quake](https://github.com/espressif/esp32-quake)
(id Software's Quake as [quakegeneric](https://github.com/erysdren/quakegeneric)),
as an unchanged git submodule. This repository adds the badge's platform layer
in `components/quake/port/`.

Status: version 0.1.0 plays on a Tanmatsu, 26.8 fps in `timedemo demo1`.
In the app repository through
[pull request #252](https://github.com/Nicolai-Electronics/app-repository/pull/252).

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

## Keys

| Key | In the game |
|---|---|
| Arrow keys | Move and turn |
| Left space | Fire (Ctrl) |
| Middle space | Jump, swim up |
| Right space | Strafe (Alt) |
| Fn + up, down | Look up, down (Page Up, Page Down) |
| Fn + right | Centre the view (End) |
| Fn + F1 to F6 | F7 to F12 |
| Fn + F | Frame rate on or off |
| Backquote | Console |
| Volume keys | Speaker volume |
| Power button | Save the settings and go back to the launcher |

A USB keyboard and a USB mouse in the USB-A port work too. Every key can be
changed in Options, Customize controls.

## Building

```
make build DEVICE=tanmatsu           # debug build: log in /quake/log.txt
make build DEVICE=tanmatsu RELEASE=1 # release build
make install DEVICE=tanmatsu         # upload over badgelink
make run DEVICE=tanmatsu
```

Get the submodule first: `git submodule update --init --recursive`.

## Licence

GPL-3.0-or-later as a whole; the engine is GPL-2.0-or-later. See `LICENSE`
and `REUSE.toml`. Quake is a trademark of id Software; this is not an
official product.
