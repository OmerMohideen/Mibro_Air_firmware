#!/bin/sh
# Builds the start chip writer and its two scripts into build/. Build the bootloader first.
# Reads backup_PRIVATE/flash_a.bin. build/flash_layout.h then holds small pieces of the original: keep it private.
set -eu
cd "$(dirname "$0")"
OUT=../build
mkdir -p "$OUT"

python3 flash_layout.py
clang --target=thumbv7em-none-eabi -mcpu=cortex-m4 -mfloat-abi=soft \
  -Oz -ffreestanding -fno-builtin -nostdlib -fuse-ld=lld -Wall -I"$OUT" \
  -Wl,-T,linker.ld -Wl,-e,start \
  -o "$OUT/flash_writer.elf" flash_writer.c
llvm-objcopy -O binary -j .text "$OUT/flash_writer.elf" "$OUT/flash_writer.bin"

clang --target=thumbv7em-none-eabi -c -o "$OUT/hold_cpu.o" hold_cpu.s
llvm-objcopy -O binary -j .text "$OUT/hold_cpu.o" "$OUT/hold_cpu.bin"
python3 make_install_scripts.py
