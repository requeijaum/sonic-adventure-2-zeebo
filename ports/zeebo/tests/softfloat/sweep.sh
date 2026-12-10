#!/bin/bash
# sweep.sh OUT MODE JOBS: directed sweeps (see sf_sweep.c) split over JOBS qemu guests, compared with the host hashes.
#   MODE 1: all 2^23 b-mantissas x 8 a-mantissas for mul/div/add/sub (about 335M operations); MODE 2: exhaustive i2f/ui2f/f2iz (3 x 2^32).
O=$1; MODE=$2; JOBS=$3
mkdir -p $O; rm -f $O/s$MODE.*
ARCH="-march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft"
for j in $(seq 0 $((JOBS - 1))); do (
    arm-none-eabi-gcc -O2 $ARCH -ffreestanding -fno-builtin -nostdlib -nostartfiles -w -DMODE=$MODE -DSHARD=$j -DNSHARD=$JOBS -DSF_PFX=nf_ \
        -Wl,-Ttext=0x10000 -o $O/s$MODE.$j.elf sf_sweep.c ${SF_SRC:-../../pending/softfloat_arm.S} -lgcc || exit 1
    gcc -O2 -msse2 -mfpmath=sse -ffp-contract=off -DHOST -DMODE=$MODE -DSHARD=$j -DNSHARD=$JOBS -o $O/s$MODE.$j.host sf_sweep.c &&
    $O/s$MODE.$j.host > $O/s$MODE.$j.h
    nice timeout 20000 qemu-system-arm -M versatilepb -cpu arm1136 -nographic -monitor none -semihosting -kernel $O/s$MODE.$j.elf > $O/s$MODE.$j.out 2>&1
) & done
wait
fail=0
for j in $(seq 0 $((JOBS - 1))); do
    grep '^RES' $O/s$MODE.$j.out > $O/s$MODE.$j.res
    cmp -s $O/s$MODE.$j.res $O/s$MODE.$j.h || { echo "shard $j: hash mismatch vs host"; diff $O/s$MODE.$j.res $O/s$MODE.$j.h | head; fail=1; }
    bad=$(awk '/^BAD/ && $3 != "00000000" {print}' $O/s$MODE.$j.out); [ -n "$bad" ] && { echo "shard $j: new != libgcc: $bad"; grep MISMATCH $O/s$MODE.$j.out | head -20; fail=1; }
    [ -s $O/s$MODE.$j.res ] || { echo "shard $j: no result"; tail -3 $O/s$MODE.$j.out; fail=1; }
done
[ $fail = 0 ] && echo "PASS sweep MODE=$MODE: new == libgcc == x86 SSE on every sharded input"
exit $fail
