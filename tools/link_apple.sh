#!/bin/bash
# link_apple.sh PLATFORM ARCH MINIMUM SDL3.framework OUT OBJECTS... : link for macOS or ios without an Apple SDK.
# SDL3.framework holds everything that needs Apple's own frameworks, so this only needs names from libSystem:
# the linker says which ones are missing, and those go into a stub that stands for libSystem.
set -e
P=$1 A=$2 V=$3 FW=$4 OUT=$5; shift 5
LD=${LD64:-ld64.lld}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
stub() { printf -- "--- !tapi-tbd\ntbd-version: 4\ntargets: [ $A-$P ]\ninstall-name: '/usr/lib/libSystem.B.dylib'\nexports:\n  - targets: [ $A-$P ]\n    symbols: [ dyld_stub_binder$1 ]\n...\n" > "$T/libSystem.tbd"; }
link() { "$LD" -arch $A -platform_version $P $V $SDK -o "$OUT" -dead_strip -x -headerpad 0x1000 -rpath "$R" --error-limit=0 "$@" "$FW/$BIN" "$T/libSystem.tbd"; }
if [ $P = macos ]; then R=@executable_path/../Frameworks BIN=Versions/A/SDL3 SDK=14.0; else R=@executable_path/Frameworks BIN=SDL3 SDK=17.0; fi
stub ""
link "$@" 2> "$T/missing" && exit 0
NAMES=$(sed -n 's/.*undefined symbol: //p' "$T/missing" | sort -u | tr '\n' ',' | sed 's/,$//')
echo "from libSystem: $NAMES"
stub ", $NAMES"
link "$@"
