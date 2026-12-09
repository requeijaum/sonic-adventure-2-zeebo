# ARM build + size comparison of the generated vs the hand-written Simple vertex/texture kernels (run on the Ryzen:
#   tools/zeebo/ryzen.sh run 'sh ports/zeebo/pending/armcmp_simple.sh'). Objects go to /mnt/200GB/sa2-ryzen-work/cnkcmp_simple, not build/.
# Prints per kernel and -O level: instructions, calls (bl), calls of soft-float helpers (__aeabi_*, static count), text bytes.
set -e
O=/mnt/200GB/sa2-ryzen-work/cnkcmp_simple; rm -rf $O; mkdir -p $O/old $O/new
INC=$(arm-none-eabi-gcc -print-file-name=include)
F="-c -fno-builtin -ffreestanding -nostdinc -fno-common -ffunction-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft -mapcs-frame -mno-thumb-interwork -Wall -Wno-unused-function -I$INC -DNONMATCHING -DZEEBO -DNDEBUG -Iports/zeebo/include -isystem tools/sh4zam/include -include ports/zeebo/include/zeebo_prelude.h -Isdk/include -Isrc"
for opt in -Os -O2; do
 echo "== $opt"
 for k in VertexV VertexV1 VertexVD8 VertexVN VertexVN1 VertexVND8 VertexVNNF Texture; do
  arm-none-eabi-gcc $opt $F -o $O/old/$k.o ports/zeebo/src/gen/njCnkSimple$k.c
  arm-none-eabi-gcc $opt $F -o $O/new/$k.o ports/zeebo/pending/njCnkSimple$k.c
  for w in old new; do
   d=$(arm-none-eabi-objdump -d $O/$w/$k.o | grep -c '^ *[0-9a-f]*:')
   b=$(arm-none-eabi-objdump -d $O/$w/$k.o | grep -c '\bbl\b')
   s=$(arm-none-eabi-objdump -dr $O/$w/$k.o | grep -c 'R_ARM_CALL.*__aeabi_')
   t=$(arm-none-eabi-size $O/$w/$k.o | tail -1 | awk '{print $1}')
   printf "%-10s %s insns=%s bl=%s aeabi=%s text=%s\n" $k $w $d $b $s $t
  done
 done
done
for k in VertexVN VertexVNNF Texture; do
 echo "== calls in new $k (-O2)"
 arm-none-eabi-objdump -dr $O/new/$k.o | grep -o "__aeabi_[a-z0-9_]*\|shz_[a-z0-9_]*\|__clzsi2" | sort | uniq -c
 echo "== calls in old $k (-O2)"
 arm-none-eabi-objdump -dr $O/old/$k.o | grep -o "__aeabi_[a-z0-9_]*\|shz_[a-z0-9_]*" | sort | uniq -c
done
