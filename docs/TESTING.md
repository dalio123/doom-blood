# Testing

    blood check
    blood test

The unit tests cover text conversion, packing for saved games, a silent music chip, key codes and refusing a file that isn't a WAD.
Most of the checking is done by the modes below, which need a WAD but no window. Build the program with
`blood build --release doom.main -o doom`.

| Command | What it does |
|---|---|
| `doom --trace WAD DEMO OUT` | Plays a demo from the WAD, such as `DEMO1`, and writes one line per tic with hashes of all objects and sectors |
| `doom --frames WAD DEMO OUT SIZE STEP` | Plays a demo and hashes every frame. Writes every `STEP`th frame to `OUT.raw`. `SIZE` is the screen size, 3 to 11 |
| `doom --song WAD NUMBER OUT SECONDS` | Plays a song. Writes the chip's registers to `OUT` and samples to `OUT.raw` |
| `doom --script WAD OUT FOLDER STEPS` | Presses keys from a list and takes pictures |
| `doom --fuzz WAD FOLDER EPISODE MAP SEED TICS` | Plays a map with random input to look for crashes. Also saves and loads |
| `doom --web WAD OUT TICS` | Plays a fixed session through the functions the browser uses |

**Steps for `--script`** are separated by commas: a number of 10 or more runs that many tics (write `05` for 5), `shot` takes a picture,
`exit` finishes the level, `KEY` taps a key, and `+KEY` and `-KEY` hold and release it. Keys are single characters or `up`, `down`, `left`,
`right`, `enter`, `esc`, `tab`, `bs`, `pause`, `shift`, `ctrl`, `alt`, `space`, `minus` and `F1` to `F11`. Pictures go to `OUT.raw` as
320x200 palette indexes, and sound to `OUT.pcm`.

**`--fuzz`** writes its saved games to `FOLDER`, so use an empty one. Odd seeds walk through walls. An episode the WAD doesn't have
becomes the last one it does have.

## All builds must play the same

These play the same session natively, in WebAssembly and in the SDL version, and must write identical files:

    doom --web DOOM.WAD native.txt 3000
    node web/session_test.js OUT/doom.wasm DOOM.WAD wasm.txt 3000
    linux64/doom --session DOOM.WAD app.txt 3000
    cmp native.txt wasm.txt && cmp native.txt app.txt

Each line has the tic, the state bits, and hashes of the picture and sound. The last line is the saved game made on the way. If only the
state bits differ, one of the builds is probably older than the source.
