#!/bin/sh
# Build an SH-4 harness and run it on qemu-system-sh4 (r2d board; CPU sh7785 by default: it is the one with FSRRA and
# FSCA, which the Dreamcast's SH-4 has too and qemu gives only the SH-4A models). QEMU= names the patched binary
# (build_qemu.sh): the distro one has wrong FIPR/FTRV, printing what its serial port got.
#   ports/zeebo/tests/sh4/run.sh SRC.c [SRC.c ...] [-- OBJ.o ...]     (from the repo root, on a machine with
#                                                                    tools/sh-elf and qemu: the Ryzen)
# The sources hold test_main (hello.c, or platform_sh4.c with a case); the objects are the Dreamcast build's
# (build/dc/...). Output stops at the line "DONE", or after 20 s. qemu's r2d starts a raw "kernel" at 0xac800000
# (P2 of 0x8c800000), so the harness links there and runs a binary. Unresolved symbols are ignored: the
# Dreamcast objects name things the harness never calls.
set -e
HERE=$(dirname "$0")
SH_ELF=${SH_ELF:-tools/sh-elf}
CC="$SH_ELF/bin/sh-elf-gcc -ml -m4-single-only -ffreestanding -nostdlib -nostdinc -O1 -w -fno-strict-aliasing"
LIBGCC=$(ls -d $SH_ELF/lib/gcc/sh-elf/*/ | head -1)
OUT=${OUT:-/tmp/sh4oracle}
mkdir -p "$OUT"
SRCS=""
while [ $# -gt 0 ] && [ "$1" != "--" ]; do SRCS="$SRCS $1"; shift; done
[ "$1" = "--" ] && shift
$CC -isystem "$LIBGCC/include" -I"$HERE" -c -o "$OUT/crt0.o" "$HERE/crt0.S"
OBJ=""
for s in $SRCS; do
    o="$OUT/$(basename "$s" .c).o"
    $CC -isystem "$LIBGCC/include" -I"$HERE" -c -o "$o" "$s"
    OBJ="$OBJ $o"
done
$CC -T "$HERE/link.ld" -Wl,--unresolved-symbols=ignore-all -o "$OUT/test.elf" "$OUT/crt0.o" $OBJ "$@" -L"$LIBGCC" -lgcc
"$SH_ELF/bin/sh-elf-objcopy" -O binary "$OUT/test.elf" "$OUT/test.bin"
timeout ${TMO:-90} ${QEMU:-qemu-system-sh4} -M r2d -cpu ${CPU:-sh7785} -kernel "$OUT/test.bin" -nographic -monitor none -serial stdio 2>/dev/null | sed "/^DONE/q"
