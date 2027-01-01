#!/bin/bash
# build_apps.sh TOOLS WORK [TARGET...] : build the Linux, 32-bit Windows, Mac, Android and iOS versions on Linux.
# TARGET is engine, linux64, linux32, win32, mac, android or ios; run engine first. README.md says what TOOLS holds.
set -e
T=$(realpath "$1"); mkdir -p "$2"; B=$(realpath "$2"); shift 2
cd "$(dirname "$0")/.."; R=$PWD
export ZIG_GLOBAL_CACHE_DIR=$B/zig ZIG_LOCAL_CACHE_DIR=$B/zig
export CLANG=${CLANG:-clang-18} LLD=${LLD:-ld.lld} LD64=${LD64:-ld64.lld}
ZIG="$T/zig/zig cc" XF=$T/dmg/SDL3/SDL3.xcframework
FLAGS="-O2 -std=gnu11 -w -DNDEBUG -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 -DWASM_RT_STACK_DEPTH_COUNT=1 -DWASM_RT_TRAP_HANDLER=doom_trap -I$T/wabt/include -I$B/gen -I$T/sdl/include"

engine() {
    BLOOD_CPU=-mno-simd128 blood build --release doom.web_root --target wasm32-unknown-unknown --emit cdylib -o "$B/engine.wasm"
    rm -rf "$B/gen"; mkdir -p "$B/gen"
    "$T/wabt/bin/wasm2c" "$B/engine.wasm" -n doom --disable-simd --num-outputs=8 -o "$B/gen/engine.c"
}
# objects NAME COMPILER... : compile everything for one system
objects() {
    local d=$B/obj-$1; shift; rm -rf "$d"; mkdir -p "$d"
    printf '%s\n' "$B"/gen/*.c "$T"/wabt/share/wabt/wasm2c/wasm-rt-{impl,mem-impl}.c "$R/app/main.c" |
        xargs -P "${JOBS:-4}" -I{} sh -c "$* $FLAGS -c {} -o $d/\$(basename {} .c).o"
}
linux() {  # NAME ARCH FLAGS
    objects "$1" $ZIG -target $2-linux-gnu.2.28 $3; mkdir -p "$B/out/$1"
    $ZIG -target $2-linux-gnu.2.28 -s -o "$B/out/$1/doom" "$B/obj-$1"/*.o "$T/sdlb-$2/libSDL3.a" -lm -ldl -lpthread -lrt
}
linux64() { linux linux64 x86_64 ""; }
linux32() { linux linux32 x86 "-msse2 -mfpmath=sse"; }
win32() {
    local m=$T/mingw/i686-w64-mingw32
    objects win32 $ZIG -target x86-windows-gnu -msse2; mkdir -p "$B/out/win32"
    $ZIG -target x86-windows-gnu -s -Wl,--subsystem,windows -o "$B/out/win32/doom32.exe" "$B"/obj-win32/*.o "$m/lib/libSDL3.dll.a"
    cp "$m/bin/SDL3.dll" "$B/out/win32/"
}
mac() {
    local a=$B/mac/Doom.app/Contents f=$XF/macos-arm64_x86_64/SDL3.framework
    objects mac64 $ZIG -target x86_64-macos.11.0; objects macarm $ZIG -target aarch64-macos.11.0
    rm -rf "$B/mac"; mkdir -p "$a"/{MacOS,Resources,Frameworks} "$B/out"
    tools/link_apple.sh macos x86_64 11.0 "$f" "$B/mac/x64" "$B"/obj-mac64/*.o
    tools/link_apple.sh macos arm64 11.0 "$f" "$B/mac/arm" "$B"/obj-macarm/*.o
    python3 tools/pack_apple.py universal "$a/MacOS/doom" "$B/mac/x64" "$B/mac/arm"
    python3 tools/pack_apple.py icns "$a/Resources/doom.icns" app/icon.png
    cp app/apple/macos.plist "$a/Info.plist"; cp -a "$f" "$a/Frameworks/"
    rm -rf "$a"/Frameworks/SDL3.framework/{Headers,Versions/A/Headers,Versions/A/Resources/CMake}
    "$T/rcs/rcodesign" sign "$B/mac/Doom.app" 2> "$B/mac/sign.log"
    python3 tools/pack_apple.py zip "$B/out/Doom-mac.zip" "$B/mac/Doom.app"
}
ios() {
    local x a=$B/ios/Payload/Doom.app f=$XF/ios-arm64/SDL3.framework
    objects ios $CLANG --target=arm64-apple-ios13.0 -nostdinc -isystem $($CLANG -print-resource-dir)/include -isystem "$T/zig/lib/libc/include/any-darwin-any"
    rm -rf "$B/ios"; mkdir -p "$a/Frameworks" "$B/out"
    tools/link_apple.sh ios arm64 13.0 "$f" "$a/doom" "$B"/obj-ios/*.o
    cp app/apple/ios.plist "$a/Info.plist"; cp -a "$f" "$a/Frameworks/"; rm -rf "$a"/Frameworks/SDL3.framework/{Headers,CMake}
    for x in 60x60@2x:120 60x60@3x:180 76x76@2x~ipad:152; do
        ffmpeg -loglevel error -y -i app/icon.png -vf "scale=${x##*:}:${x##*:}" -pix_fmt rgb24 "$a/Icon${x%:*}.png"
    done
    "$T/rcs/rcodesign" sign "$a" 2> "$B/ios/sign.log"
    python3 tools/pack_apple.py zip "$B/out/Doom.ipa" "$B/ios/Payload"
}
android() {
    local u=$T/ndk/data/data/com.termux/files/usr w=$B/android j=$T/jars l; rm -rf "$w"; mkdir -p "$w"/{cls,dex,stub} "$B/out"
    while read -r abi target headers flags extra; do
        l=$w/lib/$abi; mkdir -p "$l" "$w/stub/$abi"; cp "$T/aar/prefab/modules/SDL3-shared/libs/android.$abi/libSDL3.so" "$l/"
        # One thread runs the game, so it needs no thread-local storage, which old Androids lack.
        objects "$abi" $CLANG --target=$target ${flags//,/ } -D_Thread_local= -nostdinc -isystem $($CLANG -print-resource-dir)/include -isystem "$u/include" -isystem "$u/include/$headers" -fPIC -fvisibility=hidden -ffunction-sections -fdata-sections
        CLANG=$CLANG LLD=$LLD bash app/android/stubs.sh $target "$w/stub/$abi/libc.so" "$B/obj-$abi"/*.o
        $LLD -shared -soname libmain.so --gc-sections -s -z max-page-size=16384 -z relro -z now --no-undefined --hash-style=both \
            -o "$l/libmain.so" "$B/obj-$abi"/*.o "$l/libSDL3.so" ${extra:+"$T/$extra"} "$w/stub/$abi/libc.so"
    done <<< "arm64-v8a aarch64-linux-android24 aarch64-linux-android -O2
armeabi-v7a armv7a-linux-androideabi24 arm-linux-androideabi -mfpu=neon,-mthumb rt/librtarm.a
x86_64 x86_64-linux-android24 x86_64-linux-android -O2"
    "$j/aapt2/aapt2" compile --dir app/android/res -o "$w/res.zip"
    "$j/aapt2/aapt2" link -o "$w/base.apk" -I "$j/android-all.jar" --manifest app/android/AndroidManifest.xml \
        --min-sdk-version 24 --target-sdk-version 35 --version-code 1 --version-name 1.0 "$w/res.zip"
    javac -nowarn -Xlint:-options --release 8 -cp "$T/aar/classes.jar:$j/android-all.jar" -d "$w/cls" $(find app/android/java -name '*.java')
    java -cp "$j/r8.jar" com.android.tools.r8.D8 --release --min-api 24 --lib "$j/android-all.jar" --output "$w/dex" $(find "$w/cls" -name '*.class') "$T/aar/classes.jar" 2> "$w/d8.log"
    python3 tools/pack_apk.py "$w/base.apk" "$w/dex/classes.dex" "$w/lib" "$w/doom.apk"
    # Updates only install over a copy signed with the same key, so keep keys/ safe and private.
    [ -f keys/android.p12 ] || { echo "make keys/android.p12 and keys/android.pass with keytool first"; exit 1; }
    local cp; cp=$(find "$j/sig/usr/share/java" -name '*.jar' -type f | tr '\n' ':')
    java -cp "$cp" com.android.apksigner.ApkSignerTool sign --ks keys/android.p12 --ks-pass file:keys/android.pass --min-sdk-version 24 --out "$B/out/Doom.apk" "$w/doom.apk"
    java -cp "$cp" com.android.apksigner.ApkSignerTool verify --min-sdk-version 24 "$B/out/Doom.apk"
}
for t in "${@:-engine linux64 linux32 win32 mac android ios}"; do for x in $t; do $x; echo "built $x"; done; done
