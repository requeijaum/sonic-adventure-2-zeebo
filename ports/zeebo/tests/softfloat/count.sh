#!/bin/bash
# count.sh OUT: dynamic instruction counts per helper and operand class, libgcc ("old") vs softfloat_arm.S ("new"), qemu-system-arm -d exec
O=${1:-/mnt/200GB/sa2-ryzen-work/sftest}; mkdir -p $O
ARCH="-march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft"
F="-O2 $ARCH -ffreestanding -fno-builtin -nostdlib -nostartfiles -w -Wl,-Ttext=0x10000"
arm-none-eabi-gcc $F -o $O/c_old.elf sf_count.c sf_count_asm.S -lgcc || exit 1
arm-none-eabi-gcc $F -o $O/c_new.elf sf_count.c sf_count_asm.S ${SF_SRC:-../../pending/softfloat_arm.S} -lgcc || exit 1
for v in old new; do
    timeout 300 qemu-system-arm -M versatilepb -cpu arm1136 -nographic -monitor none -semihosting -accel tcg,one-insn-per-tb=on \
        -d exec -D $O/c_$v.log -kernel $O/c_$v.elf >/dev/null 2>&1 || true
    arm-none-eabi-nm $O/c_$v.elf > $O/c_$v.nm
done
python3 count_parse.py $O
