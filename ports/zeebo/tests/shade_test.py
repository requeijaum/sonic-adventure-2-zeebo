#!/usr/bin/env python3
"""vertex_colors_zeebo.c's shade_word against a literal model of the SH-4 sequence in
modules/shared/vertex_colors.c (EXTU.B / MULU.W / SHLR8 / AND PRODUCT_HIGH / SHLL8|16 / OR).
Compiles the C function with the host's cc and runs 200000 pseudo-random (vertex, color) pairs.

    python3 ports/zeebo/tests/shade_test.py
"""
import os
import re
import subprocess
import sys
import tempfile

SRC = os.path.join(os.path.dirname(__file__), "..", "src", "vertex_colors_zeebo.c")
M = 0xFFFFFFFF


def model(vertex, color):
    r7 = color & 0xFF
    r3 = (color >> 8) & 0xFF
    r2 = (color >> 16) & 0xFF
    r1 = (color >> 24) & 0xFF
    high = 255 << 8
    r12 = vertex
    r0 = (((r12 & 0xFF) * r7) >> 8) & 0xFF
    r12 >>= 8
    r0 |= ((r12 & 0xFF) * r3) & high
    r12 >>= 8
    r0 |= ((((r12 & 0xFF) * r2) & high) << 8) & M
    r12 >>= 8
    r0 |= ((((r12 * r1) & M) & high) << 16) & M
    return r0


def main():
    text = open(SRC).read()
    func = re.search(r"static Uint32 shade_word.*?\n}\n", text, re.S).group(0)
    prog = ("#include <stdint.h>\n#include <stdio.h>\ntypedef uint32_t Uint32;\n" + func +
            "int main(void){uint32_t s=12345;for(int i=0;i<200000;i++){uint32_t a,b;"
            "s=s*1664525u+1013904223u;a=s;s=s*1664525u+1013904223u;b=s;"
            'printf("%u %u %u\\n",a,b,shade_word(a,b));}return 0;}\n')
    with tempfile.TemporaryDirectory() as d:
        open(os.path.join(d, "t.c"), "w").write(prog)
        subprocess.run(["cc", "-O2", "-o", os.path.join(d, "t"), os.path.join(d, "t.c")], check=True)
        out = subprocess.run([os.path.join(d, "t")], capture_output=True, text=True, check=True).stdout
    bad = 0
    n = 0
    for line in out.splitlines():
        a, b, c = map(int, line.split())
        n += 1
        bad += model(a, b) != c
    print("shade_word: %d cases, %d mismatches" % (n, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
