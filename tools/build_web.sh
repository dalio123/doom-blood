#!/bin/bash
# build_web.sh FOLDER : build the browser version and its server. Needs blood and wasm-ld (or BLOOD_WASM_LD).
set -e
OUT=$(realpath -m "${1:?which folder?}"); cd "$(dirname "$0")/.."; mkdir -p "$OUT"
blood build --release doom.web_root --target wasm32-unknown-unknown --emit cdylib -o "$OUT/doom.wasm"
(cd web/server && blood build --release doom_server.main -o "$OUT/doom_server")
cp web/index.html web/doom.js "$OUT/"
