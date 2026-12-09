#!/bin/sh
# Wire the hand-written Simple Chunk kernels in (run from the repo root; idempotent). Not applied by default because it
# deletes ports/zeebo/src/gen/njCnkSimple{VertexV,VertexV1,VertexVD8,VertexVN,VertexVN1,VertexVND8,VertexVNNF,Texture}.c, which a running
# Zeebo build reads. Same shape as apply.sh (the Easy kernels):
#  - the kernels and their header go to ports/zeebo/src (tools/zeebo/asm2c.py then skips sdk/ninja/<same basename>.c, so a
#    regeneration no longer writes gen/ copies and replaced_gen.txt drops them by itself)
#  - ports/zeebo/replaced.txt names the sdk sources so the build leaves the (assembly) originals out
#  - the oracle case points at src/ instead of pending/
set -e
K="VertexV VertexV1 VertexVD8 VertexVN VertexVN1 VertexVND8 VertexVNNF Texture"
cp ports/zeebo/pending/cnk_simple_kernel.h ports/zeebo/pending/cnk_simple_math.h ports/zeebo/pending/cnk_simple_math.c ports/zeebo/src/
for k in $K; do
    cp ports/zeebo/pending/njCnkSimple$k.c ports/zeebo/src/
    rm -f ports/zeebo/src/gen/njCnkSimple$k.c
    grep -qx "sdk/ninja/njCnkSimple$k.c" ports/zeebo/replaced.txt || echo "sdk/ninja/njCnkSimple$k.c" >> ports/zeebo/replaced.txt
    sed -i "\\#^sdk/ninja/njCnkSimple$k.c\$#d" ports/zeebo/replaced_gen.txt
done
sed -i 's#ports/zeebo/pending/#ports/zeebo/src/#g' ports/zeebo/tests/sh4/cases/cnksimple.c
