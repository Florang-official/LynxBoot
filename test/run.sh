#!/bin/sh
# host-side tests of the menu config, shell and filesystems (no hardware access)
set -e
CF="-Os -fno-builtin -Isrc -Iinclude"
for f in src/core.c src/fat.c src/std/*.c; do
    gcc -c $CF $f -o build/host_$(basename $f .c).o
done
g++ -c $CF -fno-exceptions -fno-rtti src/shell.cpp -o build/host_shell.o
gcc -Isrc -Iinclude test/host.c build/host_*.o -o build/host
expect() { grep -q "$1" build/test.log || { cat build/test.log; echo "FAIL: $1"; exit 1; }; }
printf 'c\nentries\n' | KEY=1 build/host lynxboot.iso > build/test.log
expect "Example kernel"
for bits in 16 32; do
    python3 test/mkfat.py build/fat$bits.img $bits
    printf 'c\ncd hd0:/boot\nls\ncat long-file-name.txt\ncd ..\npwd\n' | KEY=1 HDD=build/fat$bits.img build/host lynxboot.iso > build/test.log
    expect "long-file-name.txt  1108"
    expect "FAT-OK"
    expect "hd0:/\$"
    echo "FAT$bits: ok"
done
echo "All tests passed."
