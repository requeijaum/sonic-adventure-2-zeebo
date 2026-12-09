#!/bin/sh
# Links the resident program's ARM objects (the ones arm_census.py compiled and link_census.py listed) with libgcc,
# which no nm census can do: it finds names defined twice and the real size. zeebo_file_* come from platform/ (BREW) in
# the applet; here three stubs stand in. Prints the link's errors and the section sizes.
#   SA2_OBJ=<dir> python3 tools/zeebo/link_census.py $SA2_OBJ && sh tools/zeebo/link_resident.sh $SA2_OBJ [OUT.elf]
set -e
O=${1:?object dir}
OUT=${2:-${TMPDIR:-/tmp}/resident.elf}
T=${TMPDIR:-/tmp}
CF="-mcpu=arm1136j-s -mfloat-abi=soft"
printf 'int zeebo_file_open(const char *p){return -1;}\nint zeebo_file_read(int h,void *b,unsigned n){return -1;}\nvoid zeebo_file_close(int h){}\n' > $T/zfile_stub.c
arm-none-eabi-gcc $CF -c -o $T/zfile_stub.o $T/zfile_stub.c
arm-none-eabi-ld -o "$OUT" -e 0 $(cat $O/resident_objs.txt) $T/zfile_stub.o $(arm-none-eabi-gcc $CF -print-libgcc-file-name)
arm-none-eabi-size "$OUT"
echo "VFP instructions: $(arm-none-eabi-objdump -d "$OUT" | grep -cE '\s(vadd|vmul|vldr|vstr|vmov|vcvt|vsqrt|vdiv)\.' || true)"
