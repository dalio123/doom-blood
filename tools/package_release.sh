#!/bin/bash
# package_release.sh APPS WEB DOOM.EXE OUT : put the built programs into the files of a release, with checksums.
# APPS is WORK/out from build_apps.sh, WEB the folder from build_web.sh, DOOM.EXE the file from build_windows.sh.
set -e
[ $# = 4 ] || { echo "usage: package_release.sh APPS WEB DOOM.EXE OUT"; exit 1; }
A=$(realpath "$1") W=$(realpath "$2") X=$(realpath "$3"); mkdir -p "$4"; O=$(realpath "$4"); cd "$(dirname "$0")/.."
[ -z "$(ls -A "$O")" ] || { echo "$O isn't empty"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
# folder NAME FILES... : a folder with the programs, the README and the licences
folder() { local n=$T/$1; shift; mkdir "$n"; cp -r README.md COPYING.md licences "$@" "$n/"; }
folder Doom-windows-64bit; cp "$X" "$T/Doom-windows-64bit/doom.exe"
folder Doom-windows-32bit "$A"/win32/{doom32.exe,SDL3.dll}
folder Doom-linux-64bit "$A/linux64/doom"
folder Doom-linux-32bit "$A/linux32/doom"
folder Doom-web "$W"/{doom.wasm,doom.js,index.html,doom_server} web/doom-web.service
chmod -R u=rwX,go=rX "$T"; chmod 755 "$T"/Doom-linux-*/doom "$T/Doom-web/doom_server"; chmod 644 "$T/Doom-web/doom.wasm"
cd "$T"
for n in Doom-windows-64bit Doom-windows-32bit Doom-web; do python3 -c 'import shutil, sys; shutil.make_archive(sys.argv[1], "zip", ".", sys.argv[2])' "$O/$n" $n; done
for n in Doom-linux-64bit Doom-linux-32bit; do tar --owner=0 --group=0 --numeric-owner -czf "$O/$n.tar.gz" $n; done
install -m 644 "$A/Doom-mac.zip" "$O/"; install -m 644 "$A/Doom.apk" "$O/Doom-android.apk"; install -m 644 "$A/Doom.ipa" "$O/Doom-ios.ipa"
cd "$O"; sha256sum Doom-* > SHA256SUMS.txt; cat SHA256SUMS.txt
