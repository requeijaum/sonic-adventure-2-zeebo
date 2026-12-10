# Bit-exact test of ports/zeebo/pending/softfloat_arm.S under qemu-system-arm, run on the Ryzen:
#   tools/zeebo/ryzen.sh run 'make -C ports/zeebo/tests/softfloat check'            (quick: ~1M pairs)
#   tools/zeebo/ryzen.sh run 'make -C ports/zeebo/tests/softfloat check PAIRS=100000000 JOBS=8'
#   tools/zeebo/ryzen.sh run 'make -C ports/zeebo/tests/softfloat count'            (dynamic instruction counts, old vs new)
# The guest (sf_guest.c) runs every helper twice -- new (nf_ prefix) and libgcc -- on the same operand stream and compares; the host
# (sf_host.c, x86 SSE) hashes the same stream; the hashes must be identical.  NaN results are compared as "is NaN" only.
PAIRS ?= 1000000
JOBS  ?= 4
SEED0 ?= 1
O     ?= /mnt/200GB/sa2-ryzen-work/sftest
CC    := arm-none-eabi-gcc
ARCH  := -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft
QEMU  := qemu-system-arm -M versatilepb -cpu arm1136 -nographic -monitor none -semihosting

.PHONY: check count clean link-check sweep exhaustive divmodel
check: $(O)/host
	@./run.sh "$(O)" $(PAIRS) $(JOBS) $(SEED0)

$(O)/host: sf_host.c sf_gen.h sf_ops.h
	@mkdir -p $(O)
	gcc -O2 -msse2 -mfpmath=sse -ffp-contract=off -fno-fast-math -o $@ sf_host.c

sweep:                                  # all 2^23 mantissas of b x hard mantissas of a: mul, div, add, sub
	@./sweep.sh "$(O)" 1 $(JOBS)

exhaustive:                             # i2f, ui2f, f2iz over every 32-bit input
	@./sweep.sh "$(O)" 2 $(JOBS)

divmodel:                               # exhaustive host check of the fdiv reciprocal (all 2^23 divisors)
	gcc -O2 -o $(O)/divmodel divmodel.c && $(O)/divmodel

count:
	@./count.sh "$(O)"

link-check:
	@./linkcheck.sh "$(O)"

clean:
	rm -rf $(O)
