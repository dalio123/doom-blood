#!/bin/bash
# stubs.sh TARGET OUT.so OBJECTS... : an empty stand-in for Android's libc.so with the names the objects need from it.
# The real one is on the phone. Needs CLANG, LLD and nm.
set -e
T=$1 OUT=$2; shift 2; D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
nm -u "$@" | awk '/ U /{print $2}' | sort -u > "$D/need"; nm --defined-only "$@" | awk 'NF==3{print $3}' | sort -u > "$D/have"
comm -23 "$D/need" "$D/have" | grep -v '^SDL_' | while read -r s; do
    case $s in __aeabi_mem*) echo "void $s(void){}";; __aeabi_*) ;; stderr) echo "void *stderr;";; *) echo "void $s(void){}";; esac
done > "$D/libc.c"
$CLANG --target=$T -fno-builtin -ffreestanding -w -fPIC -c "$D/libc.c" -o "$D/libc.o"
$LLD -shared -soname libc.so -o "$OUT" "$D/libc.o"
