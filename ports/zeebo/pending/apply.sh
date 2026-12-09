#!/bin/sh
# Wire the hand-written Easy Chunk vertex kernels in (run from the repo root; idempotent). Not applied by default because it
# deletes ports/zeebo/src/gen/njCnkEasyVertex{V,V1,VD8,VN,VN1,VND8}.c, which a running Zeebo build reads.
#  - the kernels and their header go to ports/zeebo/src (tools/zeebo/asm2c.py then skips sdk/ninja/<same basename>.c, so a
#    regeneration no longer writes gen/ copies and replaced_gen.txt drops them by itself)
#  - ports/zeebo/replaced.txt names the sdk sources so the build leaves the (assembly) originals out
#  - the oracle case points at src/ instead of pending/
set -e
K="V V1 VD8 VN VN1 VND8"
cp ports/zeebo/pending/cnk_easy_kernel.h ports/zeebo/src/
for k in $K; do
    cp ports/zeebo/pending/njCnkEasyVertex$k.c ports/zeebo/src/
    rm -f ports/zeebo/src/gen/njCnkEasyVertex$k.c
    grep -qx "sdk/ninja/njCnkEasyVertex$k.c" ports/zeebo/replaced.txt || echo "sdk/ninja/njCnkEasyVertex$k.c" >> ports/zeebo/replaced.txt
    sed -i "\#^sdk/ninja/njCnkEasyVertex$k.c\$#d" ports/zeebo/replaced_gen.txt
done
sed -i 's#ports/zeebo/pending/#ports/zeebo/src/#g' ports/zeebo/tests/sh4/cases/cnkeasy.c
