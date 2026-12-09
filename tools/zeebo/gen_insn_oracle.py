#!/usr/bin/env python3
"""Write ports/zeebo/tests/sh4/cases/insn.c: the instruction-level oracle for tools/zeebo/asm2c.py.

For each instruction (or short sequence) of a table, the case holds two versions that start from the same random state of the
SH-4's registers (r0-r12, the two banks of floats, FPUL, MACL, T) and memory: inline SH-4 assembly (what qemu runs) and the C that
asm2c writes for the same lines (what the host runs). The state each leaves is compared by oracle.py. Run:

  python3 tools/zeebo/gen_insn_oracle.py && python3 ports/zeebo/tests/sh4/oracle.py insn
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
import asm2c  # noqa: E402

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")

# (name, lines, hints). hints: ptr = registers that hold addresses into the scratch block (r0 too when a +R0 form),
# pos = floats made positive and non-zero, fpul = 'int' | 'angle' | 'float', small = int registers kept small,
# ulps = tolerance for the float results
I = []


def add(name, lines, **h):
    if isinstance(lines, str):
        lines = [lines]
    I.append((name, lines, h))


for ins in ["ADD #5,R1", "ADD #-7,R1", "ADD R2,R1", "ADDC R2,R1", "SUB R2,R1", "NEG R2,R1", "AND #H'0F,R0", "AND R2,R1",
            "OR R2,R1", "TST R2,R1", "TST #H'55,R0", "CMP/EQ #0,R0", "CMP/EQ #-3,R0", "CMP/EQ R2,R1", "CMP/GE R2,R1",
            "CMP/GT R2,R1", "CMP/HS R2,R1", "CMP/PL R1", "CMP/PZ R1", "DT R1", "MOVT R1", "EXTU.B R2,R1", "EXTU.W R2,R1",
            "EXTS.W R2,R1", "SHLL R1", "SHLR R1", "SHAR R1", "SHLL2 R1", "SHLL8 R1", "SHLL16 R1", "SHLR2 R1", "SHLR8 R1",
            "SHLR16 R1", "ROTR R1", "ROTCL R1", "SHLD R2,R1", "SHAD R2,R1", "MOV #-5,R1", "MOV #100,R1", "MOV R2,R1"]:
    add(re.sub(r"\W", "_", ins), ins, mix=True)
add("MUL_L", ["MUL.L R1,R2", "STS MACL,R3"], mix=True)

for ins in ["MOV.L @R4+,R1", "MOV.L @R4,R1", "MOV.L @(R0,R4),R1", "MOV.L R1,@-R4", "MOV.L R1,@R4", "MOV.L R1,@(R0,R4)",
            "MOV.W @R4+,R1", "MOV.W @R4,R1"]:
    add(re.sub(r"\W", "_", ins), ins, ptr=[4], r0small=True)

for ins in ["FADD FR1,FR2", "FSUB FR1,FR2", "FMUL FR1,FR2", "FMAC FR0,FR1,FR2", "FNEG FR1", "FABS FR1", "FCMP/GT FR1,FR2",
            "FCMP/EQ FR1,FR2", "FLDI0 FR3", "FLDI1 FR3", "FLDS FR1,FPUL", "FSTS FPUL,FR3"]:
    add(re.sub(r"\W", "_", ins), ins)
add("FDIV", "FDIV FR1,FR2", pos=True, ulps=2)
add("FSQRT", "FSQRT FR1", pos=True, ulps=2)
add("FSRRA", "FSRRA FR1", pos=True, ulps=2)
add("FLOAT", "FLOAT FPUL,FR3", fpul="int")
add("FTRC", "FTRC FR1,FPUL")
add("FSCA", "FSCA FPUL,DR2", fpul="angle", ulps=32)
add("FIPR", "FIPR FV4,FV8")
add("FTRV", "FTRV XMTRX,FV4")
add("FTRV_8", "FTRV XMTRX,FV8")
for ins in ["FMOV.S @R4+,FR1", "FMOV.S @R4,FR1", "FMOV.S @(R0,R4),FR1", "FMOV.S FR1,@-R4", "FMOV.S FR1,@R4",
            "FMOV.S FR1,@(R0,R4)", "FMOV.S FR1,FR2", "FMOV FR1,FR2"]:
    add(re.sub(r"\W", "_", ins), ins, ptr=[4], r0small=True)
for ins in ["FMOV @R4+,DR2", "FMOV @R4,DR2", "FMOV @(R0,R4),DR2", "FMOV DR2,@-R4", "FMOV DR2,@R4", "FMOV DR2,@(R0,R4)",
            "FMOV DR2,DR4", "FMOV DR2,XD4", "FMOV XD4,DR2", "FMOV @R4+,XD2", "FMOV XD2,@-R4", "FMOV XD2,DR6",
            "FMOV.S FR7,@-R4", "FMOV.S @R4+,FR7", "FMOV.S FR3,@R4", "FMOV.S FR2,@(R0,R4)"]:
    add("SZ_" + re.sub(r"\W", "_", ins), ["FSCHG", ins, "FSCHG"], ptr=[4], r0small=True, align8=True)
add("FRCHG_ADD", ["FRCHG", "FADD FR1,FR2", "FRCHG"])
add("FRCHG_FTRV", ["FRCHG", "FTRV XMTRX,FV4", "FRCHG"])
add("FRCHG_FMOV", ["FRCHG", "FMOV.S @R4+,FR3", "FRCHG"], ptr=[4])

STATE_WORDS = 51  # r[16] f[16] x[16] fpul macl t

SH_LOAD = []
SH_SAVE = []


def sh_asm(lines):
    out = []
    for l in lines:
        l = re.sub(r"H'([0-9A-Fa-f]+)", r"0x\1", l)
        l = l.lower()
        if l.startswith("fmov.s") and "@" not in l:
            l = l.replace("fmov.s", "fmov")   # the register move has no .s in gas
        out.append(l)
    return out


def c_string_lines(lst):
    return "\n".join('        "%s\\n\\t"' % x for x in lst)


def sh_function(name, lines):
    pro = ["mov.l 2f,r14", "mov.l @r14,r14", "bra 3f", "nop", ".align 2", "2: .long _cur_state", "3:", "mov r14,r13", "add #64,r13"]
    pro += ["fmov.s @r13+,fr%d" % i for i in range(16)]
    pro += ["frchg"] + ["fmov.s @r13+,fr%d" % i for i in range(16)] + ["frchg"]
    pro += ["mov.l @r13+,r0", "lds r0,fpul", "mov.l @r13+,r0", "lds r0,macl", "mov.l @r13+,r0", "cmp/eq #1,r0"]
    pro += ["mov.l @(%d,r14),r%d" % (4 * i, i) for i in range(14)]
    epi = ["mov.l r0,@(0,r14)"] + ["mov.l r%d,@(%d,r14)" % (i, 4 * i) for i in range(1, 14)]
    epi += ["mov r14,r13", "mov #127,r0", "add r0,r13", "mov #77,r0", "add r0,r13"]   # r14 + 204
    epi += ["movt r0", "mov.l r0,@-r13", "sts macl,r0", "mov.l r0,@-r13", "sts fpul,r0", "mov.l r0,@-r13"]
    epi += ["frchg"] + ["fmov.s fr%d,@-r13" % i for i in range(15, -1, -1)] + ["frchg"]
    epi += ["fmov.s fr%d,@-r13" % i for i in range(15, -1, -1)]
    body = pro + sh_asm(lines) + epi
    clob = ", ".join('"r%d"' % i for i in range(14)) + ", " + ", ".join('"fr%d"' % i for i in range(16)) + ', "memory"'
    return ("static void sh_%s(struct st *s)\n{\n    cur_state = s;\n    __asm__ volatile(\n%s\n        : : \"i\"(&cur_state) : %s);\n}\n" %
            (name, c_string_lines(body), clob + ', "r14"'))


def host_function(name, lines):
    stmts = asm2c.translate_snippet(lines)
    out = ["static void host_%s(struct st *s)\n{" % name,
           "    uintptr_t _zr[16];", "    float _zf0[16], _zf1[16];", "    zasm_fpul_t _zfpul;", "    uint32_t _zmacl;", "    int _zT;",
           "    uint32_t _zstk[64];", "    int i;", "    (void)_zstk;",
           "    for (i = 0; i < 16; i++) { _zr[i] = s->r[i]; _zf0[i] = s->f[i]; _zf1[i] = s->x[i]; }",
           "    _zfpul.u = s->fpul; _zmacl = s->macl; _zT = s->t;"]
    out += stmts
    out += ["    for (i = 0; i < 16; i++) { s->r[i] = (unsigned)_zr[i]; s->f[i] = _zf0[i]; s->x[i] = _zf1[i]; }",
            "    s->fpul = _zfpul.u; s->macl = _zmacl; s->t = _zT;", "}"]
    return "\n".join(out) + "\n"


def main():
    head = """/* GENERATED by tools/zeebo/gen_insn_oracle.py: the instruction-level oracle of tools/zeebo/asm2c.py. Each test runs one
 * instruction (or a short sequence) from a random state, as SH-4 inline assembly on qemu and as the C asm2c writes for it on the
 * host, and prints the state it leaves. Needs the patched qemu.
 * zeebo: ports/zeebo/src/libm_zeebo.c
 * ulps: 32 */
#include "../oracle.h"


struct st {
    unsigned r[16];
    float f[16];
    float x[16];
    unsigned fpul, macl, t;
};

static unsigned mem[16] __attribute__((aligned(32)));
struct st *cur_state;
"""
    host_pre = """
#ifndef __sh__
#include <stdint.h>
#include "zasm.h"
#endif
"""
    body = [head, host_pre]
    names = []
    only = sys.argv[1:]
    for name, lines, h in I:
        if only and not any(o in name for o in only):
            continue
        try:
            host = host_function(name, lines)
        except asm2c.Skip as e:
            print("skip", name, e)
            continue
        body.append("#ifdef __sh__\n" + sh_function(name, lines) + "#else\n" + host + "#endif\n")
        names.append((name, h))
    body.append("""
static void run(void (*fn)(struct st *), const char *tag, const struct st *in, struct st *out)
{
    *out = *in;
    fn(out);
}
""")
    body.append("#ifdef __sh__\n#define FN(n) sh_##n\n#else\n#define FN(n) host_##n\n#endif\n")
    body.append("static float gridf(float range) { return rndf(range); }\n")
    body.append("#define REL(v) ((v) >= (unsigned)(unsigned long)mem && (v) < (unsigned)(unsigned long)mem + 64 ? (v) - (unsigned)(unsigned long)mem : (v))\n")
    body.append("void oracle_run(void)\n{\n    int k, round, i;\n    unsigned hh;\n    struct st a, b;\n")
    for name, h in names:
        body.append("    emit(\"test_%s\", %d);\n" % (name, 0))
        body.append("    for (round = 0; round < 24; round++) {\n")
        body.append("        for (i = 0; i < 16; i++) { a.r[i] = %s; a.f[i] = %s; a.x[i] = gridf(8.0F); }\n" % (
            "(unsigned)(rnd() % 7 == 0 ? 0u : rnd() % 5 == 0 ? 0xFFFFFFFFu : (rnd() << 8) ^ rnd())" if h.get("mix") else "rnd() >> 4",
            "gridf(8.0F)" if not h.get("pos") else "(0.5F + (rndf(8.0F) < 0 ? -rndf(8.0F) : rndf(8.0F)))"))
        if h.get("pos"):
            body.append("        for (i = 0; i < 16; i++) { a.f[i] = a.f[i] < 0 ? -a.f[i] : a.f[i]; if (a.f[i] < 0.25F) a.f[i] += 0.5F; }\n")
        if h.get("ptr"):
            for r in h["ptr"]:
                body.append("        a.r[%d] = (unsigned)(unsigned long)mem + 16 + %s;\n" % (r, "8 * (rnd() % 2)" if h.get("align8") else "4 * (rnd() % 4)"))
            if h.get("r0small"):
                body.append("        a.r[0] = %s;\n" % ("8 * (rnd() % 2)" if h.get("align8") else "4 * (rnd() % 3)"))
        fp = h.get("fpul")
        body.append("        a.fpul = %s;\n" % ("(unsigned)((int)(rnd() % 2000) - 1000)" if fp == "int" else "rnd() << 5" if fp == "angle" else "fbits(gridf(8.0F))"))
        body.append("        a.macl = rnd(); a.t = rnd() & 1;\n")
        body.append("        for (i = 0; i < 16; i++) mem[i] = rnd() * 2654435761u;\n")
        # in-memory side effects are compared through the second struct's view of mem
        body.append("        run(FN(%s), \"%s\", &a, &b);\n" % (name, name))
        if os.environ.get("INSN_DETAIL"):
            body.append("        for (i = 0; i < 4; i++) emit(\"in_f\", fbits(a.f[i]));\n")
        if h.get("ulps") or os.environ.get("INSN_DETAIL"):
            body.append("        for (i = 0; i < 14; i++) emit(\"r\", REL(b.r[i]));\n")
            body.append("        for (i = 0; i < 16; i++) { emit(\"f_f\", fbits(b.f[i])); emit(\"f_x\", fbits(b.x[i])); }\n")
            body.append("        emit(\"fpul\", b.fpul); emit(\"macl\", b.macl); emit(\"t\", b.t);\n")
            body.append("        for (i = 0; i < 16; i++) emit(\"mem\", mem[i]);\n")
        else:
            # exact tests: one hash of the whole final state per round keeps the serial output short
            body.append("        hh = 2166136261u;\n")
            body.append("        for (i = 0; i < 14; i++) hh = (hh ^ REL(b.r[i])) * 16777619u;\n")
            body.append("        for (i = 0; i < 16; i++) hh = (((hh ^ fbits(b.f[i])) * 16777619u) ^ fbits(b.x[i])) * 16777619u;\n")
            body.append("        hh = (hh ^ b.fpul) * 16777619u; hh = (hh ^ b.macl) * 16777619u; hh = (hh ^ b.t) * 16777619u;\n")
            body.append("        for (i = 0; i < 16; i++) hh = (hh ^ mem[i]) * 16777619u;\n")
            body.append("        emit(\"hash\", hh);\n")
        body.append("    }\n")
    body.append("}\n")
    open(os.path.join(ROOT, "ports/zeebo/tests/sh4/cases/insn.c"), "w").write("".join(body))
    print("tests:", len(names))


if __name__ == "__main__":
    main()
