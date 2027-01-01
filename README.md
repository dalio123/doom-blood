# Doom, written in Blood

A port of the original Doom (1993) in the Blood language, for Windows, Linux, Mac, Android, iPhone, iPad and web browsers. It has no
game data of its own: you supply the WAD from your copy of Doom.

The game itself is about 11,000 lines of Blood, plus 4,700 lines of tables generated from the original source. On 64-bit Windows and in
the browser it needs no other libraries. The other systems use SDL.

| Guide | What is in it |
|---|---|
| [Playing](docs/PLAYING.md) | WADs, settings, saved games, cheats, fixing problems |
| [How the code works](docs/ARCHITECTURE.md) | The design, every source file, the WebAssembly interface |
| [Building](docs/BUILDING.md) | Building for each system |
| [Testing](docs/TESTING.md) | The test commands |
| [Making a release](docs/RELEASING.md) | Versions, packaging, publishing |
| [Contributing](CONTRIBUTING.md) | Reporting bugs and changing the code |
| [Changes](CHANGELOG.md) | What is in each version |

## Download

Get the file for your system from the [releases page](https://github.com/dalio123/doom-blood/releases), or
[build it yourself](docs/BUILDING.md).

| System | File |
|---|---|
| Windows 10 and 11, 64-bit | `Doom-windows-64bit.zip` |
| Windows 10, 32-bit | `Doom-windows-32bit.zip`. Keep `SDL3.dll` next to `doom32.exe` |
| Linux, 64-bit Intel and AMD | `Doom-linux-64bit.tar.gz` |
| Linux, 32-bit Intel and AMD | `Doom-linux-32bit.tar.gz` |
| macOS 11 or later, Intel and Apple Silicon | `Doom-mac.zip` |
| Android 7 or later | `Doom-android.apk` |
| iPhone and iPad, iOS 13 or later | `Doom-ios.ipa`, which you have to sign yourself |
| Web browsers | `Doom-web.zip`, with a server for 64-bit Linux (glibc 2.34 or later) |

**Linux:** needs glibc 2.28 or later (2018) and X11 or XWayland. If it won't start, run `chmod +x doom`. Saved games are in
`~/.local/share/blood-doom`. If there is no file window, put the WAD next to `doom`.

**Mac:** unpack the zip and open Doom. The app isn't notarized by Apple, so macOS blocks it the first time: go to System
Settings, Privacy & Security, and choose Open Anyway. Saved games are in `~/Library/Application Support/blood-doom`.

**Android:** copy `Doom-android.apk` and your WAD to the phone, open the APK, and allow installing from that source. Then start Doom
and tap to choose the WAD. The app keeps its own copy.

The Mac and iOS versions have never been run on a real device.

**iPhone and iPad:** Apple only runs signed apps. Sign and install `Doom-ios.ipa` with your own Apple ID, using a tool such as
Sideloadly or AltStore, or with Xcode. With a free Apple ID it stops working after 7 days, until you sign it again. Then copy the WAD
to the Doom folder in the Files app (On My iPhone, Doom), or with Finder on a Mac, and tap the screen.

**Touch controls:** put your left thumb anywhere on the left to move, and drag on the right to turn. The buttons are FIRE, USE, GUN
(next weapon), MAP and MENU. A keyboard and mouse work too. Saved games are named with the date and time.

**Web browsers:** unpack the zip, run `./doom_server 1993 . /path/to/DOOM.WAD` in its folder, and open `http://localhost:1993`.
Anyone who can open the page can also download the WAD, so keep it on your own network.

## Play on 64-bit Windows

1. Put `doom.exe` in a folder of its own, one you can write to (not Program Files).
2. Put your WAD next to it: `DOOM.WAD`, `DOOM2.WAD`, `PLUTONIA.WAD`, `TNT.WAD` or the shareware
   `DOOM1.WAD`. Without one, the game asks you to pick a file and remembers it.
3. Start `doom.exe`.

You can also drag a WAD onto `doom.exe`. From a command line, the first WAD is the main one and the
rest are add-ons: `doom.exe DOOM2.WAD mymap.wad`.

Settings (`doom.cfg`) and saved games (`doomsav0.dsg` to `doomsav5.dsg`) are kept next to the program.

## Controls

| Action | Keys |
|---|---|
| Move | W and S, or up and down arrows |
| Step sideways | A and D, or comma and full stop |
| Turn | Mouse, or left and right arrows |
| Fire | Left mouse button or Ctrl |
| Open and use | E, Space or right mouse button |
| Run | Shift |
| Turn keys step sideways | hold Alt |
| Weapons | 1 to 7, or the mouse wheel |
| Automap | Tab (F follow, G grid, M mark, C clear marks, 0 whole map, - and = zoom) |
| Menu | Esc |
| Save, load, quicksave, quickload | F2, F3, F6, F9 |
| Volume, detail, messages, brightness | F4, F5, F8, F11 |
| End game, quit | F7, F10 |
| Screen size | - and = |
| Pause | Pause |
| Full screen | Alt+Enter |

The original [cheat codes](docs/PLAYING.md#cheat-codes) work. To run all the time, set `"alwaysrun":true` in `doom.cfg`; Shift
then walks.

## What is different from the original

- One player only. There is no network play.
- Saved games use their own format and can't be exchanged with other versions of Doom.
- No limits on how much can be on screen, so busy scenes don't lose walls or sprites.
- Add-ons that need changes to the program (DeHackEd patches, Boom or ZDoom features) aren't supported.

## Build

With Blood and a WebAssembly linker, on Linux:

    blood check && blood test
    tools/build_web.sh OUT
    OUT/doom_server 1993 OUT /path/to/DOOM.WAD

Then open `http://localhost:1993`. The server gives the WAD to anyone who can open the page, so keep it on your own network unless
the WAD is one you may share, such as the shareware `DOOM1.WAD` or Freedoom. Saved games and settings stay in the browser.

[docs/BUILDING.md](docs/BUILDING.md) covers Windows, Linux, Mac, Android and iOS, and how to regenerate the tables.

## Licence and credits

GNU General Public License, version 2 or later; see [COPYING.md](COPYING.md).

- Doom source code, copyright id Software 1993-1996, released under the GPL.
- Music driver behaviour and tables from Chocolate Doom, copyright Simon Howard and contributors, GPL.
- SDL, copyright Sam Lantinga, zlib licence; wasm2c's runtime from WABT, Apache 2.0 licence. See `licences`.
- Blood's runtime, which is part of the programs, copyright Anomaly, MIT licence. Its own notices are in `licences` too.
- FM chip emulation after Nuked OPL3, copyright Alexey Khokholov, LGPL 2.1 or later.

Doom is a trademark of id Software. This port isn't connected with or endorsed by id Software.
