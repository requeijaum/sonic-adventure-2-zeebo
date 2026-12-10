#!/bin/bash
# run.sh OUT PAIRS JOBS SEED0: PAIRS operand pairs split over JOBS qemu guests (seeds SEED0..), compared with the host hashes
O=$1; PAIRS=$2; JOBS=$3; SEED0=$4
PER=$((PAIRS / JOBS))
mkdir -p $O; rm -f $O/g*.out $O/h*.out $O/g*.res $O/g*.elf
ARCH="-march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft"
build() { # seed
    arm-none-eabi-gcc -O2 $ARCH -ffreestanding -fno-builtin -nostdlib -nostartfiles -w -DSEED=$1 -DITERS=$PER -DSF_PFX=nf_ \
        -Wl,-Ttext=0x10000 -o $O/g$1.elf sf_guest.c sf_guest_asm.S ${SF_SRC:-../../pending/softfloat_arm.S} -lgcc
}
one() { # seed
    s=$1
    build $s || exit 1
    nice timeout 6000 qemu-system-arm -M versatilepb -cpu arm1136 -nographic -monitor none -semihosting -kernel $O/g$s.elf > $O/g$s.out 2>&1
    $O/host $s $PER > $O/h$s.out
}
seeds=$(seq $SEED0 $((SEED0 + JOBS - 1)))
for s in $seeds; do ( one $s ) & done
wait
fail=0
for s in $seeds; do
    grep '^RES' $O/g$s.out > $O/g$s.res
    if ! cmp -s $O/g$s.res $O/h$s.out; then echo "seed $s: HASH MISMATCH vs host"; diff $O/g$s.res $O/h$s.out | head -20; fail=1; fi
    bad=$(awk '/^BAD/ && $3 != "00000000" {print}' $O/g$s.out)
    if [ -n "$bad" ]; then echo "seed $s: new != libgcc:"; echo "$bad"; grep '^MISMATCH' $O/g$s.out | head -40; fail=1; fi
    if [ "$(grep -c '^RES' $O/g$s.out)" -lt 20 ]; then echo "seed $s: guest did not finish"; tail -5 $O/g$s.out; fail=1; fi
done
[ $fail = 0 ] && echo "PASS: $PAIRS pairs x $(grep -c '^RES' $O/g$SEED0.out) operations, new == libgcc == x86 SSE (NaN-ness only for NaNs)"
exit $fail
