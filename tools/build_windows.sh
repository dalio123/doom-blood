#!/bin/bash
# build_windows.sh OUT.exe : cross-build for 64-bit Windows from Linux.
# Needs blood, clang and lld-link, plus import libraries for Blood's own runtime in $WINLIB
# (kernel32, synchronization, bcrypt, ws2_32, ntdll, advapi32, ucrt), for example from the Windows SDK.
set -e
OUT=$(realpath -m "${1:-doom.exe}"); cd "$(dirname "$0")/.."
: "${WINLIB:?set WINLIB to a folder with the Windows import libraries}"
CC=${BLOOD_CC:-clang}
python3 tools/gen_libs.py package.blood "$WINLIB"
for l in user32 gdi32 winmm comdlg32; do lld-link /lib "/def:$WINLIB/$l.def" "/out:$WINLIB/$l.lib" /machine:x64; done
if [ ! -e "$WINLIB/msvcrt.lib" ]; then
    $CC --target=x86_64-pc-windows-msvc -O2 -c tools/crt_shim.c -o "$WINLIB/crt.obj"
    lld-link /lib "/out:$WINLIB/msvcrt.lib" "$WINLIB/crt.obj"
fi
LIB=$WINLIB BLOOD_CC=$CC blood build --release doom.main --target windows-x64 -o "$OUT"
