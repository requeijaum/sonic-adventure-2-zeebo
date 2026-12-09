# instruction cost of single soft-float operations vs the cs_* routines (see armdyn.sh); prints insns per operation
set -e
O=/mnt/200GB/sa2-ryzen-work/cnkop; rm -rf $O; mkdir -p $O
F="-fno-builtin -ffreestanding -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft -w -Iports/zeebo/pending -nostartfiles -nostdlib -Wl,-Ttext=0x10000 ${OPT:--O2}"
n() { arm-none-eabi-gcc $F -DBENCH=$1 -DNN=$2 -o $O/b.elf ports/zeebo/pending/armop.c ports/zeebo/pending/cnk_simple_math.c -lgcc
  timeout 60 qemu-system-arm -M versatilepb -cpu arm1136 -nographic -monitor none -serial none -semihosting -accel tcg,one-insn-per-tb=on -d exec -D $O/b.log -kernel $O/b.elf >/dev/null 2>&1 || true
  grep -c '^Trace' $O/b.log; }
for b in "0 fmul" "1 fadd" "2 fdiv" "3 chain4(3mul+3add)" "4 cs_dot4" "5 (a*b)*c+d_chain" "6 cs_scr" "7 cs_fma" "8 cs_dot3" "9 pow17_chain(5mul)" "10 cs_pow17"; do
  set -- $b; x=$(n $1 8); y=$(n $1 72); echo "$2: $(( (y - x) / 64 )) insns"
done
