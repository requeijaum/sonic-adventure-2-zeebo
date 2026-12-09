# ARM build + size comparison of the generated vs the hand-written Easy vertex kernels (run on the Ryzen:
#   tools/zeebo/ryzen.sh run 'sh ports/zeebo/pending/armcmp.sh'). Objects go to /mnt/200GB/sa2-ryzen-work/cnkcmp, not build/.
set -e
O=/mnt/200GB/sa2-ryzen-work/cnkcmp; rm -rf $O; mkdir -p $O/old $O/new
INC=$(arm-none-eabi-gcc -print-file-name=include)
F="-c -fno-builtin -ffreestanding -nostdinc -fno-common -ffunction-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft -mapcs-frame -mno-thumb-interwork -Wall -Wno-unused-function -I$INC -DNONMATCHING -DZEEBO -DNDEBUG -Iports/zeebo/include -isystem tools/sh4zam/include -include ports/zeebo/include/zeebo_prelude.h -Isdk/include -Isrc"
for opt in -Os -O2; do
 echo "== $opt"
 for k in V V1 VD8 VN VN1 VND8; do
  arm-none-eabi-gcc $opt $F -o $O/old/$k.o ports/zeebo/src/gen/njCnkEasyVertex$k.c
  arm-none-eabi-gcc $opt $F -o $O/new/$k.o ports/zeebo/pending/njCnkEasyVertex$k.c
  for w in old new; do
   d=$(arm-none-eabi-objdump -d $O/$w/$k.o | grep -c '^ *[0-9a-f]*:')
   b=$(arm-none-eabi-objdump -d $O/$w/$k.o | grep -c '\bbl\b')
   t=$(arm-none-eabi-size $O/$w/$k.o | tail -1 | awk '{print $1}')
   printf "%-5s %s insns=%s bl=%s text=%s\n" $k $w $d $b $t
  done
 done
done
echo "== calls in new VN (-O2)"
arm-none-eabi-objdump -dr $O/new/VN.o | grep -o "__aeabi_[a-z0-9_]*\|shz_[a-z0-9_]*" | sort | uniq -c
