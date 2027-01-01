# How the code works

The port follows the original C source closely, so most files in `src` match one or more of its files. The same game code runs
everywhere. Only the thin layer that owns the window, clock, sound and files changes.

```
                     src/*.blood (the game)
                    /                      \
     platform.blood, win32.blood        web.blood (exports doom_* functions)
                   |                        |
          64-bit Windows program        doom.wasm
                                       /          \
                              web/doom.js      wasm2c -> C + app/main.c + SDL
                               (browser)       (Linux, Mac, Android, iOS, 32-bit Windows)
```

## Main ideas

- **One `Game` value.** Everything the C version kept in globals is in the `Game` struct in `game.blood`, passed as `mut g: Game`.
- **Indexes instead of pointers.** Level data and objects are `i32` indexes into lists, and `-1` is null. `ix()` turns an index into a
  slice position. A negative index becomes huge, so it stops the program instead of reading the wrong memory.
- **One graphics buffer.** `Wad.pool` holds all WAD files back to back, then the composed texture columns. A texel is always one offset.
- **Wrapping is marked.** Blood checks integer overflow. Functions that rely on C's wraparound have `@overflow(wrap)`.
- **Fixed rate.** The game runs 35 tics a second. `run_tic` advances it and `draw_frame` draws a 320x200 picture with palette colours.
  If more than 4 tics are due, the platform loops run only one and skip the lost time.
- **Files stay outside.** The game only sets `gameaction` to ask for a load or save. The platform loop does it between tics.

## Source files

| File | What it does | Original files |
|---|---|---|
| `main.blood` | Program entry and command line | |
| `defs.blood` | Core types, constants, fixed-point maths | `doomdef`, `doomdata`, `r_defs`, `m_fixed` |
| `game.blood` | The `Game` state, level flow, demos | `g_game`, `d_main` |
| `display.blood` | Input, and drawing a whole frame | `d_main`, `g_game` |
| `wad.blood` | WAD files, textures, flats, sprites | `w_wad`, `r_data` |
| `render.blood` | The 3D view | `r_main`, `r_bsp`, `r_segs`, `r_plane`, `r_things`, `r_draw` |
| `video.blood` | Pictures, text, screen melt | `v_video`, `f_wipe` |
| `p_setup.blood` | Loading a level | `p_setup` |
| `p_mobj.blood` | Thinkers, object movement, spawning | `p_tick`, `p_mobj` |
| `p_map.blood` | Collision, shooting, line of sight | `p_maputl`, `p_map`, `p_sight` |
| `p_enemy.blood` | Monster behaviour | `p_enemy` |
| `p_player.blood` | Pickups, damage, movement, weapons | `p_inter`, `p_user`, `p_pspr` |
| `p_special.blood` | Doors, lifts, floors, lights, switches, teleports | `p_spec`, `p_switch`, `p_doors`, `p_plats`, `p_ceilng`, `p_floor`, `p_lights`, `p_telept` |
| `st_stuff.blood` | Status bar and cheats | `st_stuff`, `st_lib`, `m_cheat` |
| `hu_stuff.blood` | Messages and level names | `hu_stuff` |
| `am_map.blood` | Automap | `am_map` |
| `m_menu.blood` | Menus | `m_menu` |
| `wi_stuff.blood` | Screens between levels | `wi_stuff` |
| `f_finale.blood` | Story text and endings | `f_finale` |
| `sound.blood` | Sound effects and mixing | `s_sound` |
| `music.blood` | MUS and MIDI player | Chocolate Doom's `i_oplmusic` |
| `opl.blood` | The OPL2 music chip | Nuked OPL3 |
| `save.blood`, `pack.blood` | Settings, and saved games | `p_saveg` |
| `platform.blood`, `win32.blood` | Window, input, sound and main loop on Windows | |
| `web.blood` | The functions WebAssembly exports | |
| `headless.blood` | Test modes without a window | |
| `doom_tests.blood` | Unit tests | |
| `info`, `tables`, `strings`, `names`, `audiotab` | Generated tables: don't edit | `info`, `tables`, `sounds`, `d_englsh` |

## Saved games

A saved game (`doomsavN.dsg`) is the text `BLOODDOOM1`, a line with its name, then little-endian 32-bit numbers: a mark for the WAD,
skill, episode, map, and the level state. Each function in `pack.blood` both reads and writes, so the two can't drift apart. A save for
a different WAD, or one that is damaged, is refused with a message.

## The WebAssembly interface

`doom.wasm` imports nothing. The host calls these functions, and passes back the handle that `doom_start` returns:

| Function | Use |
|---|---|
| `doom_start` | Start from the bytes of a WAD and the settings text. Returns 0 if it isn't a Doom WAD |
| `doom_key`, `doom_release` | A key went down or up; let go of all keys |
| `doom_tics` | Run some tics with mouse input and draw. Returns the state bits |
| `doom_screen` | Copy out the picture: 320x200 RGBA, 256,000 bytes |
| `doom_sound` | Copy out the next samples: 44,100 Hz, stereo, 16-bit |
| `doom_put_save`, `doom_get_save`, `doom_changed_saves` | Move saved games in and out |
| `doom_get_settings` | Copy out the settings as JSON |

State bits: 1 quit, 2 wants the mouse, 4 menu or question open, 8 game in progress, 16 typing a save name, 32 asking yes or no.

Byte arrays are passed as address and length. Get memory with `blood_alloc` and return it with `blood_free`. Memory can move when it
grows, so make new views after each call.

## The web server

`web/server` serves exactly four files: the page, its script, `doom.wasm` and the WAD. Every other path gives 404.
`web/doom-web.service` is an example systemd service that expects everything in `/opt/doom`.
