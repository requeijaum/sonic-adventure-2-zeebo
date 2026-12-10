#!/bin/bash
# linkcheck.sh OUT: compiles a few of the port's ARM sources (soft-float, armv6, the flags of ports/zeebo/pending/armdyn.sh), then links them the
# way tools/zeebo/link_resident.sh does (ld -e 0 objs ... libgcc.a) once without and once with softfloat_arm.o placed BEFORE libgcc:
# reports duplicate-symbol errors and which libgcc float members still get pulled in (via -Map).  Run from ports/zeebo/tests/softfloat.
O=${1:-/mnt/200GB/sa2-ryzen-work/sftest}/link; rm -rf $O; mkdir -p $O
ROOT=$(cd ../../../.. && pwd)
CF="-march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft"
INC=$(arm-none-eabi-gcc -print-file-name=include)
F="-O2 $CF -fno-builtin -ffreestanding -nostdinc -fno-common -fno-unwind-tables -fno-asynchronous-unwind-tables -mapcs-frame -mno-thumb-interwork -w -I$INC -DNONMATCHING -DZEEBO -DNDEBUG -I$ROOT/ports/zeebo/include -isystem $ROOT/tools/sh4zam/include -include $ROOT/ports/zeebo/include/zeebo_prelude.h -I$ROOT/sdk/include -I$ROOT/src -I$ROOT/ports/zeebo/pending"
objs=""
for f in ports/zeebo/src/cnk_simple_math.c ports/zeebo/src/libm_zeebo.c ports/zeebo/src/njClipZ.c ports/zeebo/src/gen/njDirectDraw_src.c ports/zeebo/pending/njCnkSimpleVertexVN.c ports/zeebo/src/mesh_zeebo.c ports/zeebo/src/areas_zeebo.c; do
    b=$(basename $f .c)
    if arm-none-eabi-gcc $F -c -o $O/$b.o $ROOT/$f 2>$O/$b.err; then objs="$objs $O/$b.o"; echo "compiled $f"; else echo "skip $f (does not compile standalone)"; fi
done
LG=$(arm-none-eabi-gcc $CF -print-libgcc-file-name)
arm-none-eabi-gcc -c $CF -o $O/softfloat_arm.o $ROOT/ports/zeebo/pending/softfloat_arm.S || exit 1
echo "undefined float helpers referenced by these objects:"
arm-none-eabi-nm -u $objs 2>/dev/null | awk '/__aeabi|__(add|sub|mul|div|eq|ne|lt|le|gt|ge|cmp|float|fix)sf/ {print $2}' | sort | uniq -c | sort -rn
for v in old new; do
    extra=""; [ $v = new ] && extra=$O/softfloat_arm.o
    arm-none-eabi-ld -o $O/$v.elf -e 0 --unresolved-symbols=ignore-all -Map=$O/$v.map $objs $extra $LG 2> $O/$v.ld.err
    echo "== link $v: exit $?  $(grep -c 'multiple definition' $O/$v.ld.err) multiple-definition errors; $(wc -l < $O/$v.ld.err) ld messages"
    echo "   libgcc members pulled in:"; grep -E '^\s*\.text\s+0x[0-9a-f]+\s+0x[0-9a-f]+\s+.*libgcc\.a\(' $O/$v.map | sed 's/.*libgcc.a(\(.*\))/     \1/' | sort -u | tr '\n' ' '; echo
done
echo "== symbols defined once (new): "; arm-none-eabi-nm $O/new.elf | grep -E ' [TtWw] (__aeabi_(f(add|sub|rsub|mul|div|cmp[a-z]*)|cf[a-z]+|i2f|ui2f|l2f|ul2f|f2iz)|__(add|sub|mul|div|eq|ne|lt|le|gt|ge|cmp)sf[23]|__floatsisf|__fixsfsi)$' | wc -l
arm-none-eabi-nm $O/new.elf | grep -E ' [TtWw] __aeabi_(fadd|fmul|fdiv)$'
