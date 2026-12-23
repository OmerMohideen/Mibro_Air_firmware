#!/bin/sh
# Builds the bootloader (the scripts call it "starter") into build/. Rebuild the installer after this.
set -eu
cd "$(dirname "$0")"
OUT=../build
mkdir -p "$OUT"

clang --target=thumbv7em-none-eabi -mcpu=cortex-m4 -mfloat-abi=soft \
  -Oz -ffreestanding -fno-builtin -nostdlib -fuse-ld=lld -Wall \
  -Wl,-T,linker.ld -Wl,-e,hook \
  -o "$OUT/bootloader.elf" bootloader.c

llvm-objcopy -O binary "$OUT/bootloader.elf" "$OUT/bootloader.bin"
echo "bootloader.bin $(wc -c < "$OUT/bootloader.bin") bytes"
