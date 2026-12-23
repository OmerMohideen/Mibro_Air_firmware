#!/bin/sh
# Builds the watch system into build/. Needs clang, lld, llvm and python3.
# Use: sh firmware/build.sh      -> build/mibro_os.bat
set -eu
cd "$(dirname "$0")"
OUT=../build
mkdir -p "$OUT"

# Every file is compiled by itself. -flto then lets the linker drop and merge functions across files:
# without it the code is about 2 KB too big for the watch.
clang --target=thumbv7em-none-eabi -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=softfp \
  -O2 -fno-inline-functions -fno-math-errno -ffp-contract=fast -fno-unroll-loops \
  -flto -ffreestanding -nostdlib -fuse-ld=lld \
  -Wall -Wno-missing-braces -Wno-misleading-indentation \
  -Isrc -Wl,-T,linker.ld -Wl,-e,start -Wl,--emit-relocs \
  -o "$OUT/os.elf" $(find src -name '*.c' | LC_ALL=C sort)

llvm-objcopy -O binary -j .text "$OUT/os.elf" "$OUT/code.bin"
llvm-objcopy -O binary -j .data1 "$OUT/os.elf" "$OUT/data.bin"
llvm-objcopy -O binary -j .far1 "$OUT/os.elf" "$OUT/far.bin"
python3 make_update_script.py
