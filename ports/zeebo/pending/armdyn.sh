# Dynamic ARM1136 instruction counts of the generated (old) vs hand-written (new) Simple kernels, per vertex, under qemu-system-arm
# (-accel tcg,one-insn-per-tb=on -d exec: one logged line per instruction executed, soft-float helpers included). Run on the Ryzen:
#   tools/zeebo/ryzen.sh run 'sh ports/zeebo/pending/armdyn.sh'
# For each kernel it runs 16 and 80 vertices (and the texture strip as visible and hidden) and prints (n80 - n16) / 64.
set -e
O=/mnt/200GB/sa2-ryzen-work/cnkdyn; rm -rf $O; mkdir -p $O
INC=$(arm-none-eabi-gcc -print-file-name=include)
F="-fno-builtin -ffreestanding -nostdinc -fno-common -fno-unwind-tables -fno-asynchronous-unwind-tables -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft -mapcs-frame -mno-thumb-interwork -w -I$INC -DNONMATCHING -DZEEBO -DNDEBUG -Iports/zeebo/include -isystem tools/sh4zam/include -include ports/zeebo/include/zeebo_prelude.h -Isdk/include -Isrc -Iports/zeebo/pending"
OPT=${OPT:--O2}
run() { # name srcfile extra-defines nv
  arm-none-eabi-gcc $OPT $F $3 -DNV=$4 -o $O/$1.elf -nostartfiles -nostdlib -Wl,-Ttext=0x10000 ports/zeebo/pending/armdyn.c $2 -lgcc 2>$O/$1.err || { echo "build $1 failed"; head -5 $O/$1.err; return 1; }
  timeout 120 qemu-system-arm -M versatilepb -cpu arm1136 -nographic -monitor none -serial none -semihosting -accel tcg,one-insn-per-tb=on -d exec -D $O/$1.log -kernel $O/$1.elf >/dev/null 2>&1 || true
  grep -c '^Trace' $O/$1.log
}
count() { # label kernel-suffix oldsrc newsrc defines
  for w in old new; do
    src=$3; [ $w = new ] && src="$4 ports/zeebo/pending/cnk_simple_math.c"
    a=$(run ${w}_$2_16 "$src" "-DK=$2 $5" 16); b=$(run ${w}_$2_80 "$src" "-DK=$2 $5" 80)
    echo "$1 $w: n16=$a n80=$b per-vertex=$(( (b - a) / 64 ))"
  done
}
G=ports/zeebo/src/gen; N=ports/zeebo/pending
for k in VertexV VertexV1 VertexVD8 VertexVN VertexVN1 VertexVND8; do
  count $k $k $G/njCnkSimple$k.c $N/njCnkSimple$k.c ""
done
count VNNF-first VertexVNNF $G/njCnkSimpleVertexVNNF.c $N/njCnkSimpleVertexVNNF.c "-DNF -DHEAD=0x0"
count VNNF-mid VertexVNNF $G/njCnkSimpleVertexVNNF.c $N/njCnkSimpleVertexVNNF.c "-DNF -DHEAD=0x100"
count VNNF-last VertexVNNF $G/njCnkSimpleVertexVNNF.c $N/njCnkSimpleVertexVNNF.c "-DNF -DHEAD=0x200"
# texture: per vertex of a strip of visible triangles (MIRROR picks the winding), ambient 0 and 0.2
for m in 0 0x80000000; do for a in 0.0F 0.2F; do
  count "Texture mirror=$m ambient=$a" Texture $G/njCnkSimpleTexture.c $N/njCnkSimpleTexture.c "-DTEXTURE -DMIRROR=$m -DAMBIENT=$a"
done; done
