# Building

All builds are made on Linux. The code was written with [Blood](https://github.com/anomalyco/blood) 0.0.28; Blood is young, so other
versions may need changes.

## Browser

Needs Blood and `wasm-ld`, which is part of LLVM's lld. If it isn't on your `PATH`, give its location in `BLOOD_WASM_LD`. The `rust-lld`
that comes with Rust works too, through a link named `wasm-ld`.

    tools/build_web.sh OUT
    OUT/doom_server PORT OUT /path/to/DOOM.WAD

## 64-bit Windows

Needs Blood, clang and `lld-link`. `WINLIB` is a folder with import libraries for `kernel32`, `synchronization`, `bcrypt`, `ws2_32`,
`ntdll`, `advapi32` and `ucrt`, for example from the Windows SDK. The script writes the other libraries into the same folder.

    WINLIB=/path/to/libs tools/build_windows.sh doom.exe

## Test program for Linux

    blood build --release doom.main -o doom

This has no window, only the modes in [TESTING.md](TESTING.md). To play on Linux, use the build below.

## Linux, 32-bit Windows, Mac, Android and iOS

Blood has no 32-bit target besides WebAssembly, and needs Apple's own tools for some of the rest. So these versions use the WebAssembly
engine, turned into C by wasm2c. `app/main.c` gives it a window, sound, touch and files through SDL.

    tools/build_apps.sh TOOLS WORK engine
    tools/build_apps.sh TOOLS WORK linux64 linux32 win32 mac android ios

Run `engine` first, then any of the others. The results are in `WORK/out`. `JOBS` sets how many compilers run at once (4).

`TOOLS` holds these, unpacked:

| Name | What |
|---|---|
| `zig` | zig 0.17.1 |
| `wabt` | WABT 1.0.42 |
| `sdl` | SDL 3.4.22 source |
| `mingw`, `dmg`, `aar` | SDL's own packages for Windows, Apple systems and Android |
| `sdlb-x86_64`, `sdlb-x86` | Static SDL built for glibc 2.28. Build the 32-bit one without `_TIME_BITS=64` |
| `rcs` | rcodesign 0.29 |
| `ndk` | Termux's ndk-sysroot |
| `rt/librtarm.a` | zig's compiler-rt for 32-bit ARM |
| `jars` | r8, aapt2, Robolectric's android-all, apksig |

It also uses clang 18, lld, Python 3 and `nm`, with Java for Android and ffmpeg for the iOS icons. `CLANG`, `LLD` and `LD64` choose
other compilers and linkers.

**Android signing key:** the build needs `keys/android.p12` and its password in `keys/android.pass`. Make them once with `keytool`, for
example:

    mkdir -m 700 keys
    openssl rand -hex 12 > keys/android.pass
    keytool -genkeypair -keystore keys/android.p12 -storetype PKCS12 -storepass:file keys/android.pass \
        -alias doom -keyalg RSA -keysize 3072 -validity 10000 -dname CN=Doom

An update only installs over a copy signed with the same key. Git ignores `keys`; keep it private and keep a backup.

## Generated tables

`src/tables.blood`, `info.blood`, `strings.blood`, `names.blood` and `audiotab.blood` come from the original sources:

    git clone https://github.com/id-Software/DOOM
    git clone -b chocolate-doom-3.1.0 https://github.com/chocolate-doom/chocolate-doom
    python3 tools/gen_tables.py DOOM/linuxdoom-1.10 src
    python3 tools/gen_names.py DOOM/linuxdoom-1.10 src/names.blood
    python3 tools/gen_audio.py chocolate-doom src/audiotab.blood

Use that version of Chocolate Doom. Later code stores the chip's `exprom` table with its values already doubled, and `opl.blood` doubles
them itself, so the music would come out wrong.
