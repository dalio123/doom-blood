# Playing

The [README](../README.md) covers installing and the controls. This page has the rest: WADs, settings, saved games, cheats and problems.

## Which WADs work

| Game | File |
|---|---|
| Doom, shareware (first episode) | `DOOM1.WAD` |
| Doom and The Ultimate Doom | `DOOM.WAD` |
| Doom II | `DOOM2.WAD` |
| Final Doom | `TNT.WAD`, `PLUTONIA.WAD` |
| [Freedoom](https://freedoom.github.io), free to download | `freedoom1.wad`, `freedoom2.wad` |

Add-on WADs need the 64-bit Windows version: `doom.exe DOOM2.WAD mymap.wad`. The other versions open one WAD. Add-ons that need DeHackEd,
Boom or ZDoom don't work.

If several WADs are next to the program, Doom II is chosen first, then Doom. To play another one, start the program with its name.

## Where settings and saved games are

| Version | Place | Settings file |
|---|---|---|
| Windows, 64-bit | next to the program | `doom.cfg` |
| Windows, 32-bit | next to the program | `settings.json` |
| Linux | `~/.local/share/blood-doom` | `settings.json` |
| Mac | `~/Library/Application Support/blood-doom` | `settings.json` |
| Android, iPhone, iPad | inside the app | `settings.json` |
| Browser | inside the browser, for that address only | none |

Saved games are `doomsav0.dsg` to `doomsav5.dsg`. They work on every system, but only with the WAD they were made with. Removing the app or
clearing the browser's data deletes them.

## Settings

The settings are JSON. Most can also be changed in the menus. Close the game before you edit the file.

| Name | Values | Normal |
|---|---|---|
| `sound`, `music` | volume, 0 to 15 | 8 |
| `mouse` | sensitivity, 0 to 9 | 5 |
| `screensize` | 3 to 11; 11 hides the status bar | 10 |
| `lowdetail` | `true` or `false` | `false` |
| `messages` | `true` or `false` | `true` |
| `gamma` | brightness, 0 to 4 | 0 |
| `alwaysrun` | `true` to run without Shift; Shift then walks | `false` |
| `fullscreen` | `true` or `false`, 64-bit Windows only | `false` |
| `wad` | the WAD you picked last, 64-bit Windows only | |

## Cheat codes

Type these while playing. They are the original ones.

| Code | Effect |
|---|---|
| `iddqd` | Can't be hurt |
| `idkfa` | All weapons, ammunition, armour and keys |
| `idfa` | The same without keys |
| `idclip` or `idspispopd` | Walk through walls |
| `idchoppers` | Chainsaw |
| `idclev` and two digits | Go to a level: `idclev23` is episode 2 map 3, or map 23 in Doom II |
| `idmus` and two digits | Play the music of a level |
| `idbehold` and a letter | `v` invulnerable, `s` berserk, `i` invisible, `r` radiation suit, `a` map, `l` light |
| `idmypos` | Show where you are |
| `iddt`, on the automap | Show the whole map, then everything in it |

## Problems

| Problem | What to do |
|---|---|
| "The WAD has no Doom maps" | You opened an add-on. Open the main WAD, such as `DOOM.WAD` |
| "that save doesn't fit this wad" | The save was made with another WAD, or the file is damaged |
| "game not saved: can't write to the folder" | Move the program out of Program Files, to a folder of your own |
| No music, but sounds work | The WAD has no `GENMIDI` lump, which holds the instruments |
| Linux: nothing happens | Run `chmod +x doom`, then start it from a terminal to see why |
| Browser: the mouse doesn't turn | Click the picture. Browsers only give a page the mouse after a click |
| Browser: no sound | Click the page once |
| Browser: "The server can't read its Doom WAD" | Check the WAD's path and that the server may read it |
