#!/usr/bin/env python3
"""Translate the SH-4 assembly bodies of the Ninja files (#pragma inline_asm) into C that does what the instructions do.

The Zeebo's ARM has no SH-4 instructions; the Chunk drawers and the other Ninja kernels are written in assembly. This
turns each body into a C function with the SH-4's register file as locals (R0..R15, FR0..FR15 of both banks, FPUL,
T, MACL), the control flow as gotos and the delay slots in their place. The results are checked against the SH-4
(ports/zeebo/tests/sh4: the instruction semantics and whole kernels on qemu).

  asm2c.py [-o OUTDIR] FILE.c ...      writes OUTDIR/<basename> for each file that translates, lists those that do not

A body with something this does not model (a jump table, a call whose signature is unknown) is left alone and reported.
"""
import os
import re
import sys

class Skip(Exception):
    pass

# the callees a JSR may name: (symbol in C, int args from r4.., float args from fr4.., result kind)
CALLS = {
    "_modff": ("modff", "fi", "f"),
}

FLOAT_TYPES = ("Float", "float")


def num(s):
    s = s.strip()
    if s.startswith("#"):
        s = s[1:]
    m = re.fullmatch(r"(-?)H'([0-9A-Fa-f]+)", s)
    if m:
        v = int(m.group(2), 16)
        return -v if m.group(1) else v
    if re.fullmatch(r"-?\d+", s):
        return int(s)
    raise Skip("number " + s)


def fnum(s):
    m = re.fullmatch(r"F'(.*)", s.strip())
    if not m:
        raise Skip("float " + s)
    return float(m.group(1).replace("S", "e"))


class Fn:
    def __init__(self, name, sig, lines):
        self.name = name
        self.sig = sig
        self.lines = lines
        self.out = []
        self.labels = {}      # label -> list of (kind, payload) pool/data entries
        self.state_at = {}    # label -> (sz, fr)
        self.sz = 0
        self.fr = 0
        self.live = True
        self.tmp = 0
        self.used_stack = False
        self.has_data = {}

    # ---- parsing
    def parse(self):
        items = []   # (label|None, op|None, args)
        pending = []
        for raw in self.lines:
            l = raw.split("!")[0].strip()
            if not l or l.startswith("/*") or l.startswith("*"):
                continue
            while True:
                m = re.match(r"^([?\w]+):\s*(.*)$", l)
                if not m:
                    break
                pending.append(m.group(1))
                l = m.group(2)
            if not l:
                continue
            parts = l.split(None, 1)
            op = parts[0]
            args = [a.strip() for a in re.split(r",(?![^()]*\))", parts[1])] if len(parts) > 1 else []
            if op in (".ALIGN", ".IMPORT", ".EXPORT"):
                continue
            items.append((pending, op, args))
            pending = []
        if pending:
            items.append((pending, None, []))
        # data blocks: a label followed by .DATA/.FDATA/.RES directives; they sit after the code
        code = []
        data = {}
        cur = None
        for labs, op, args in items:
            if op is not None and op.startswith("."):
                if labs:
                    cur = labs[0]
                    for x in labs:
                        data[x] = data.get(cur, [])
                        data[x] = data[cur] if cur in data else []
                    data[cur] = []
                    for x in labs:
                        data[x] = data[cur]
                if cur is None:
                    continue   # padding after a return or an .ALIGN
                data[cur].append((op, args))
            else:
                cur = None
                code.append((labs, op, args))
        self.code = code
        self.data = data

    # ---- emit helpers
    def e(self, s):
        s = re.sub(r"\br\[", "_zr[", s)
        s = re.sub(r"\bf([01])\[", r"_zf\1[", s)
        s = re.sub(r"\bfpul\b", "_zfpul", s)
        s = re.sub(r"\bT\b", "_zT", s)
        s = re.sub(r"\bmacl\b", "_zmacl", s)
        s = re.sub(r"\bstk\b", "_zstk", s)
        s = re.sub(r"\bc(\d+)\b", r"_zc\1", s)
        s = re.sub(r"\btgt(\d+)\b", r"_ztgt\1", s)
        self.out.append("    " + s)

    def fb(self, i, bank=None):
        b = self.fr if bank is None else bank
        return "f%d[%d]" % (b, i)

    def FR(self, s):
        m = re.fullmatch(r"FR(\d+)", s)
        if not m:
            raise Skip("FR operand " + s)
        return self.fb(int(m.group(1)))

    def R(self, s):
        m = re.fullmatch(r"R(\d+)", s)
        if not m:
            raise Skip("R operand " + s)
        return "r[%d]" % int(m.group(1))

    def pair(self, s):
        """the two registers of a DRn/XDn (n even): (high, low) as FRn, FRn+1 of the right bank"""
        m = re.fullmatch(r"(DR|XD|FR)(\d+)", s)
        if not m:
            raise Skip("pair operand " + s)
        n = int(m.group(2))
        kind = m.group(1)
        if kind == "FR":
            # with SZ = 1 the encoding of FRn, n odd, is the back bank's pair XDn-1
            kind = "XD" if n & 1 else "DR"
            n &= ~1
        bank = self.fr if kind == "DR" else 1 - self.fr
        return self.fb(n, bank), self.fb(n + 1, bank)

    def mem(self, s):
        """address expression of a memory operand, plus a pre/post step: (addr, pre, post)"""
        m = re.fullmatch(r"@-R(\d+)", s)
        if m:
            return ("r[%s]" % m.group(1), "pre", int(m.group(1)))
        m = re.fullmatch(r"@R(\d+)\+", s)
        if m:
            return ("r[%s]" % m.group(1), "post", int(m.group(1)))
        m = re.fullmatch(r"@R(\d+)", s)
        if m:
            return ("r[%s]" % m.group(1), None, 0)
        m = re.fullmatch(r"@\(R0,R(\d+)\)", s)
        if m:
            return ("(r[0] + r[%s])" % m.group(1), None, 0)
        m = re.fullmatch(r"@\((\d+),R(\d+)\)", s)
        if m:
            return ("(r[%s] + %s)" % (m.group(2), m.group(1)), None, 0)
        raise Skip("memory operand " + s)

    def load(self, size, s, dst):
        """emit: dst = the word at a memory operand (size 4), with its pre/post step"""
        addr, step, reg = self.mem(s)
        if step == "pre":
            self.e("r[%d] -= %d;" % (reg, size))
        self.e("%s = *(uint32_t *)%s;" % (dst, addr))
        if step == "post":
            self.e("r[%d] += %d;" % (reg, size))

    # ---- literal pool
    def pool_word(self, lab):
        """the 32-bit value an entry of a data block holds: ('imm', int) | ('sym', name) | ('float', bits)"""
        if lab not in self.data or not self.data[lab]:
            raise Skip("pool label " + lab)
        op, args = self.data[lab][0]
        if op == ".DATA.L":
            a = args[0]
            if re.fullmatch(r"-?(H')?[0-9A-Fa-f]+", a) and not a.startswith("_"):
                return ("imm", num(a) & 0xFFFFFFFF)
            m = re.fullmatch(r"(_\w+)(\+(\d+))?", a)
            if m:
                return ("sym", m.group(1), int(m.group(3) or 0))
            raise Skip("data " + a)
        if op == ".FDATA.S":
            import struct
            return ("imm", struct.unpack("<I", struct.pack("<f", fnum(args[0])))[0])
        raise Skip("pool kind " + op)

    # ---- flow
    def flow_label(self, lab):
        if lab in self.state_at:
            sz, fr = self.state_at[lab]
            if self.live and (sz, fr) != (self.sz, self.fr):
                raise Skip("fpscr state at %s" % lab)
            self.sz, self.fr = sz, fr
        elif not self.live:
            raise Skip("label %s reached with no known state" % lab)
        self.live = True

    def note_target(self, lab):
        st = (self.sz, self.fr)
        if lab in self.state_at and self.state_at[lab] != st:
            raise Skip("fpscr state at branch to " + lab)
        self.state_at[lab] = st

    def cname(self, lab):
        return "L_" + lab.lstrip("?")

    # ---- translate
    def translate(self, snippet=False):
        self.parse()
        code = self.code
        i = 0
        while i < len(code):
            labs, op, args = code[i]
            for lab in labs:
                self.out.append("%s:;" % self.cname(lab))
                self.flow_label(lab)
            if op is None:
                i += 1
                continue
            delay = None
            if op == "MOVA" and self.jump_table(i):
                i += 4
                continue
            if op in ("BRA", "BF/S", "BT/S", "JSR", "RTS", "JMP", "BRAF"):
                if i + 1 >= len(code):
                    raise Skip("branch at the end")
                delay = code[i + 1][1:]
                if code[i + 1][0]:
                    # a label on the slot: the slot runs on the branch's path (a copy here) and again where the label is
                    # reached; the original stays in the stream after the branch
                    if op not in ("BRA", "BF/S", "BT/S"):
                        raise Skip("labelled delay slot of " + op)
                else:
                    i += 1
            self.insn(op, args, delay)
            i += 1
        if self.live and not snippet:
            # SHC puts these bodies inline and adds the return: the function ends where the instructions do
            self.epilogue()
            self.live = False
        return self.out

    def jump_table(self, i):
        """MOVA ?table,R0 / MOV.W @(R0,Rn),R0 / BRAF R0 / NOP over a table of .DATA.W label differences: a switch"""
        code = self.code
        if i + 3 >= len(code):
            return False
        (_, op0, a0), (l1, op1, a1), (l2, op2, a2), (l3, op3, a3) = code[i:i + 4]
        if not (op1 == "MOV.W" and op2 == "BRAF" and a2 == ["R0"] and op3 == "NOP" and a0[1] == "R0" and a0[0] in self.data):
            return False
        m = re.fullmatch(r"@\(R0,R(\d+)\)", a1[0])
        if not m or a1[1] != "R0":
            raise Skip("jump table form")
        table = self.data[a0[0]]
        labels = []
        for op, args in table:
            if op != ".DATA.W":
                raise Skip("jump table entry " + op)
            mm = re.fullmatch(r"(\?\w+)-(\?\w+)", args[0])
            if not mm or mm.group(2) != a0[0]:
                raise Skip("jump table entry " + args[0])
            labels.append(mm.group(1))
        reg = "r[%s]" % m.group(1)
        # the index is the byte offset in Rn, two bytes an entry
        self.e("switch ((uint32_t)%s / 2) {" % reg)
        for k, lab in enumerate(labels):
            self.note_target(lab)
            self.e("case %d: goto %s;" % (k, self.cname(lab)))
        self.e("default: __builtin_trap();")
        self.e("}")
        self.live = False
        return True

    def slot(self, delay):
        if delay is not None:
            self.insn(delay[0], delay[1], None)

    def insn(self, op, a, delay):
        e = self.e
        R, FR = self.R, self.FR
        if op == "RTS":
            self.slot(delay)
            self.epilogue()
            self.live = False
            return
        if op in ("BRA", "BF", "BT", "BF/S", "BT/S"):
            lab = a[0]
            if op in ("BF", "BT"):
                self.note_target(lab)
            if op == "BRA":
                self.slot(delay)
                self.note_target(lab)
                e("goto %s;" % self.cname(lab))
                self.live = False
            elif op in ("BF", "BT"):
                e("if (%sT) goto %s;" % ("!" if op == "BF" else "", self.cname(lab)))
            else:
                self.tmp += 1
                c = "c%d" % self.tmp
                e("{ int %s = %sT;" % (c, "!" if op == "BF/S" else ""))
                self.slot(delay)
                self.note_target(lab)
                e("if (%s) goto %s; }" % (c, self.cname(lab)))
            return
        if op == "BRAF":
            raise Skip(op)
        if op == "JMP":
            # a tail call: the callee returns to our caller
            m = re.fullmatch(r"@R(\d+)", a[0])
            if not m:
                raise Skip("JMP operand")
            self.tmp += 1
            t = "tgt%d" % self.tmp
            e("{ uintptr_t %s = r[%s];" % (t, m.group(1)))
            self.slot(delay)
            e("zasm_call(%s, _zr, _zf%d, &_zfpul); }" % (t, self.fr))
            self.epilogue()
            self.live = False
            return
        if op == "JSR":
            m = re.fullmatch(r"@R(\d+)", a[0])
            if not m:
                raise Skip("JSR operand")
            self.tmp += 1
            t = "tgt%d" % self.tmp
            e("{ uintptr_t %s = r[%s];" % (t, m.group(1)))
            self.slot(delay)
            e("zasm_call(%s, _zr, _zf%d, &_zfpul); }" % (t, self.fr))
            self.uses_call = True
            return
        if op == "FSCHG":
            self.sz ^= 1
            return
        if op == "FRCHG":
            self.fr ^= 1
            return
        if op in ("PREF", "OCBI", "NOP", "MOVCA.L"):
            if op == "MOVCA.L":
                addr, _, _ = self.mem(a[1])
                e("*(uint32_t *)%s = %s;" % (addr, R(a[0])))
            return
        handler = getattr(self, "op_" + op.replace(".", "_").replace("/", "_"), None)
        if handler is None:
            raise Skip("opcode " + op)
        handler(a)

    def epilogue(self):
        ret = self.sig["ret"]
        e = self.e
        e("zasm_xmtrx_store(_zf%d);" % (1 - self.fr))
        if ret == "void":
            e("return;")
        elif ret == "float":
            e("return f%d[0];" % self.fr)
        else:
            e("return (%s)r[0];" % self.sig["ret_text"])

    # ---- instructions (integer)
    def op_MOV(self, a):
        if a[0].startswith("#"):
            self.e("%s = (uint32_t)(int32_t)%d;" % (self.R(a[1]), num(a[0])))
        else:
            self.e("%s = %s;" % (self.R(a[1]), self.R(a[0])))

    def op_MOV_L(self, a):
        s, d = a
        if s.startswith("#") or (s.startswith("?") and not s.startswith("@")):
            if s.startswith("?"):
                v = self.pool_word(s)
            else:
                body = s[1:]
                m = re.fullmatch(r"(_\w+)(\+(\d+))?", body)
                v = ("sym", m.group(1), int(m.group(3) or 0)) if m else ("imm", num(s) & 0xFFFFFFFF)
            if v[0] == "imm":
                self.e("%s = 0x%XU;" % (self.R(d), v[1]))
            else:
                self.e("%s = (uintptr_t)&%s + %d;" % (self.R(d), self.sym(v[1]), v[2]))
        elif s.startswith("@"):
            self.load(4, s, self.R(d))
        else:
            addr, step, reg = self.mem(d)
            if step == "pre":
                self.e("r[%d] -= 4;" % reg)
            self.e("*(uint32_t *)%s = %s;" % (addr, self.R(s)))
            if step == "post":
                self.e("r[%d] += 4;" % reg)

    def sym(self, s):
        self.syms.add(s)
        return "zsym" + s

    def op_MOV_W(self, a):
        s, d = a
        if s.startswith("#"):
            self.e("%s = (uint32_t)(int32_t)%d;" % (self.R(d), (num(s) + 0x8000) % 0x10000 - 0x8000))
        elif s.startswith("?"):
            v = self.pool_word_w(s)
            self.e("%s = (uint32_t)(int32_t)%d;" % (self.R(d), v))
        else:
            addr, step, reg = self.mem(s)
            if step == "pre":
                self.e("r[%d] -= 2;" % reg)
            self.e("%s = (uint32_t)(int32_t)*(int16_t *)%s;" % (self.R(d), addr))
            if step == "post":
                self.e("r[%d] += 2;" % reg)

    def pool_word_w(self, lab):
        if lab not in self.data or not self.data[lab]:
            raise Skip("pool label " + lab)
        op, args = self.data[lab][0]
        if op == ".DATA.W":
            return (num(args[0]) + 0x8000) % 0x10000 - 0x8000
        raise Skip("pool kind " + op)

    def op_MOVA(self, a):
        if a[0].startswith("#"):
            raise Skip("MOVA #imm")
        lab = a[0]
        self.data_used.add(lab)
        self.e("r[0] = (uintptr_t)%s;" % self.dname(lab))

    def dname(self, lab):
        return "D_" + lab.lstrip("?")

    def op_ADD(self, a):
        if a[0].startswith("#"):
            self.e("%s += (uintptr_t)(intptr_t)%d;" % (self.R(a[1]), num(a[0])))
        else:
            self.e("%s += %s;" % (self.R(a[1]), self.R(a[0])))

    def op_ADDC(self, a):
        self.e("{ uint32_t s = (uint32_t)%s + (uint32_t)%s + T; T = s < (uint32_t)%s || (T && s == (uint32_t)%s); %s = s; }" % (
            self.R(a[1]), self.R(a[0]), self.R(a[1]), self.R(a[1]), self.R(a[1])))

    def op_SUB(self, a):
        self.e("%s -= %s;" % (self.R(a[1]), self.R(a[0])))

    def op_NEG(self, a):
        self.e("%s = (uint32_t)-(int32_t)%s;" % (self.R(a[1]), self.R(a[0])))

    def op_AND(self, a):
        if a[0].startswith("#"):
            self.e("%s &= %dU;" % (self.R(a[1]), num(a[0]) & 0xFFFFFFFF))
        else:
            self.e("%s &= %s;" % (self.R(a[1]), self.R(a[0])))

    def op_OR(self, a):
        self.e("%s |= %s;" % (self.R(a[1]), self.R(a[0])))

    def op_TST(self, a):
        if a[0].startswith("#"):
            self.e("T = ((uint32_t)%s & %dU) == 0;" % (self.R(a[1]), num(a[0]) & 0xFFFFFFFF))
        else:
            self.e("T = ((uint32_t)%s & (uint32_t)%s) == 0;" % (self.R(a[1]), self.R(a[0])))

    def op_CMP_EQ(self, a):
        if a[0].startswith("#"):
            self.e("T = (uint32_t)%s == (uint32_t)(int32_t)%d;" % (self.R(a[1]), num(a[0])))
        else:
            self.e("T = (uint32_t)%s == (uint32_t)%s;" % (self.R(a[1]), self.R(a[0])))

    def cmp(self, a, op, signed=True):
        t = "int32_t" if signed else "uint32_t"
        self.e("T = (%s)%s %s (%s)%s;" % (t, self.R(a[1]), op, t, self.R(a[0])))

    def op_CMP_GE(self, a):
        self.cmp(a, ">=")

    def op_CMP_GT(self, a):
        self.cmp(a, ">")

    def op_CMP_HS(self, a):
        self.cmp(a, ">=", False)

    def op_CMP_PL(self, a):
        self.e("T = (int32_t)%s > 0;" % self.R(a[0]))

    def op_CMP_PZ(self, a):
        self.e("T = (int32_t)%s >= 0;" % self.R(a[0]))

    def op_DT(self, a):
        r = self.R(a[0])
        self.e("%s -= 1; T = (uint32_t)%s == 0;" % (r, r))

    def op_MOVT(self, a):
        self.e("%s = T;" % self.R(a[0]))

    def op_EXTU_B(self, a):
        self.e("%s = (uint8_t)%s;" % (self.R(a[1]), self.R(a[0])))

    def op_EXTU_W(self, a):
        self.e("%s = (uint16_t)%s;" % (self.R(a[1]), self.R(a[0])))

    def op_EXTS_W(self, a):
        self.e("%s = (uint32_t)(int32_t)(int16_t)%s;" % (self.R(a[1]), self.R(a[0])))

    def shift(self, a, expr, tbit=None):
        r = self.R(a[0])
        if tbit:
            self.e("T = %s;" % tbit.replace("R", r))
        self.e("%s = %s;" % (r, expr.replace("R", "(uint32_t)" + r)))

    def op_SHLL(self, a):
        self.shift(a, "R << 1", "((uint32_t)R >> 31) & 1")

    def op_SHLR(self, a):
        self.shift(a, "R >> 1", "(uint32_t)R & 1")

    def op_SHAR(self, a):
        r = self.R(a[0])
        self.e("T = (uint32_t)%s & 1; %s = (uint32_t)((int32_t)%s >> 1);" % (r, r, r))

    def op_SHLL2(self, a):
        self.shift(a, "R << 2")

    def op_SHLL8(self, a):
        self.shift(a, "R << 8")

    def op_SHLL16(self, a):
        self.shift(a, "R << 16")

    def op_SHLR2(self, a):
        self.shift(a, "R >> 2")

    def op_SHLR8(self, a):
        self.shift(a, "R >> 8")

    def op_SHLR16(self, a):
        self.shift(a, "R >> 16")

    def op_ROTR(self, a):
        r = self.R(a[0])
        self.e("T = (uint32_t)%s & 1; %s = ((uint32_t)%s >> 1) | ((uint32_t)%s << 31);" % (r, r, r, r))

    def op_ROTCL(self, a):
        r = self.R(a[0])
        self.e("{ uint32_t t = ((uint32_t)%s >> 31) & 1; %s = ((uint32_t)%s << 1) | T; T = t; }" % (r, r, r))

    def op_SHLD(self, a):
        n, d = self.R(a[0]), self.R(a[1])
        self.e("{ int32_t s = (int32_t)%s; uint32_t v = (uint32_t)%s; %s = s >= 0 ? v << (s & 31) : ((s & 31) ? v >> (32 - (s & 31)) : 0); }" % (n, d, d))

    def op_SHAD(self, a):
        n, d = self.R(a[0]), self.R(a[1])
        self.e("{ int32_t s = (int32_t)%s; int32_t v = (int32_t)%s; %s = s >= 0 ? (uint32_t)v << (s & 31) : ((s & 31) ? (uint32_t)(v >> (32 - (s & 31))) : (uint32_t)(v >> 31)); }" % (n, d, d))

    def op_MUL_L(self, a):
        self.e("macl = (uint32_t)%s * (uint32_t)%s;" % (self.R(a[0]), self.R(a[1])))

    def op_STS(self, a):
        if a[0] == "MACL":
            self.e("%s = macl;" % self.R(a[1]))
        elif a[0] == "FPUL":
            self.e("%s = fpul.u;" % self.R(a[1]))
        else:
            raise Skip("STS " + a[0])

    def op_STS_L(self, a):
        if a[0] == "PR":
            addr, step, reg = self.mem(a[1])
            self.e("r[%d] -= 4; *(uint32_t *)r[%d] = 0;" % (reg, reg))
        else:
            raise Skip("STS.L " + a[0])

    def op_LDS(self, a):
        if a[1] == "FPUL":
            self.e("fpul.u = %s;" % self.R(a[0]))
        else:
            raise Skip("LDS " + a[1])

    def op_LDS_L(self, a):
        addr, step, reg = self.mem(a[0])
        if a[1] == "PR":
            self.e("r[%d] += 4;" % reg)
        elif a[1] == "FPUL":
            self.e("fpul.u = *(uint32_t *)%s; r[%d] += 4;" % (addr, reg))
        else:
            raise Skip("LDS.L " + a[1])

    # ---- floating point
    def op_FLDI0(self, a):
        self.e("%s = 0.0f;" % self.FR(a[0]))

    def op_FLDI1(self, a):
        self.e("%s = 1.0f;" % self.FR(a[0]))

    def bin(self, a, op):
        d, s = self.FR(a[1]), self.FR(a[0])
        self.e("%s = %s %s %s;" % (d, d, op, s))

    def op_FADD(self, a):
        self.bin(a, "+")

    def op_FSUB(self, a):
        self.bin(a, "-")

    def op_FMUL(self, a):
        self.bin(a, "*")

    def op_FDIV(self, a):
        self.bin(a, "/")

    def op_FMAC(self, a):
        self.e("%s = %s + %s * %s;" % (self.FR(a[2]), self.FR(a[2]), self.FR(a[0]), self.FR(a[1])))

    def op_FNEG(self, a):
        r = self.FR(a[0])
        self.e("%s = -%s;" % (r, r))

    def op_FABS(self, a):
        r = self.FR(a[0])
        self.e("%s = fabsf(%s);" % (r, r))

    def op_FSQRT(self, a):
        r = self.FR(a[0])
        self.e("%s = zasm_sqrt(%s);" % (r, r))

    def op_FSRRA(self, a):
        r = self.FR(a[0])
        self.e("%s = 1.0f / zasm_sqrt(%s);" % (r, r))

    def op_FCMP_GT(self, a):
        self.e("T = %s > %s;" % (self.FR(a[1]), self.FR(a[0])))

    def op_FCMP_EQ(self, a):
        self.e("T = %s == %s;" % (self.FR(a[1]), self.FR(a[0])))

    def op_FLOAT(self, a):
        self.e("%s = (float)(int32_t)fpul.u;" % self.FR(a[1]))

    def op_FTRC(self, a):
        self.e("fpul.u = zasm_ftrc(%s);" % self.FR(a[0]))

    def op_FLDS(self, a):
        self.e("fpul.f = %s;" % self.FR(a[0]))

    def op_FSTS(self, a):
        self.e("%s = fpul.f;" % self.FR(a[1]))

    def op_FSCA(self, a):
        s, c = self.pair(a[1])
        self.e("zasm_fsca(fpul.u, &%s, &%s);" % (s, c))

    def fv(self, s, bank=None):
        m = re.fullmatch(r"FV(\d+)", s)
        if not m or int(m.group(1)) % 4:
            raise Skip("FV operand " + s)
        n = int(m.group(1))
        b = self.fr if bank is None else bank
        return n, b

    def op_FIPR(self, a):
        (m, b), (n, b2) = self.fv(a[0]), self.fv(a[1])
        self.e("f%d[%d] = f%d[%d] * f%d[%d] + f%d[%d] * f%d[%d] + f%d[%d] * f%d[%d] + f%d[%d] * f%d[%d];" % (
            b2, n + 3, b, m, b2, n, b, m + 1, b2, n + 1, b, m + 2, b2, n + 2, b, m + 3, b2, n + 3))

    def op_FTRV(self, a):
        n, b = self.fv(a[1])
        x = 1 - self.fr
        self.e("{ float v0 = f%d[%d], v1 = f%d[%d], v2 = f%d[%d], v3 = f%d[%d];" % (b, n, b, n + 1, b, n + 2, b, n + 3))
        for i in range(4):
            self.e("f%d[%d] = f%d[%d] * v0 + f%d[%d] * v1 + f%d[%d] * v2 + f%d[%d] * v3;" % (
                b, n + i, x, i, x, 4 + i, x, 8 + i, x, 12 + i))
        self.e("}")

    def freg_move(self, a):
        # FMOV.S / FMOV with SZ = 0
        s, d = a
        if s.startswith("@") and not d.startswith("@"):
            addr, step, reg = self.mem(s)
            if step == "pre":
                self.e("r[%d] -= 4;" % reg)
            self.e("%s = *(float *)%s;" % (self.FR(d), addr))
            if step == "post":
                self.e("r[%d] += 4;" % reg)
        elif d.startswith("@"):
            addr, step, reg = self.mem(d)
            if step == "pre":
                self.e("r[%d] -= 4;" % reg)
            self.e("*(float *)%s = %s;" % (addr, self.FR(s)))
            if step == "post":
                self.e("r[%d] += 4;" % reg)
        else:
            self.e("%s = %s;" % (self.FR(d), self.FR(s)))

    def op_FMOV_S(self, a):
        self.op_FMOV(a)

    def op_FMOV(self, a):
        if not self.sz:
            self.freg_move(a)
            return
        s, d = a
        if re.match(r"(DR|XD|FR)\d+$", s) and re.match(r"(DR|XD|FR)\d+$", d):
            sh, sl = self.pair(s)
            dh, dl = self.pair(d)
            self.e("%s = %s; %s = %s;" % (dh, sh, dl, sl))
        elif s.startswith("@"):
            addr, step, reg = self.mem(s)
            h, l = self.pair(d)
            if step == "pre":
                self.e("r[%d] -= 8;" % reg)
            self.e("%s = ((float *)%s)[0]; %s = ((float *)%s)[1];" % (l, addr, h, addr))
            if step == "post":
                self.e("r[%d] += 8;" % reg)
        else:
            addr, step, reg = self.mem(d)
            h, l = self.pair(s)
            if step == "pre":
                self.e("r[%d] -= 8;" % reg)
            self.e("((float *)%s)[0] = %s; ((float *)%s)[1] = %s;" % (addr, l, addr, h))
            if step == "post":
                self.e("r[%d] += 8;" % reg)


def split_sig(sig):
    # a signature that differs with NONMATCHING: the port builds with it defined, so its first branch
    sig = re.sub(r"#ifdef NONMATCHING\s*(.*?)\s*#else.*?#endif", r"\1", sig, flags=re.S)
    m = re.fullmatch(r"\s*(.*?)\s*(\w+)\s*\((.*)\)\s*", sig, re.S)
    if not m:
        raise Skip("signature " + sig)
    ret, name, params = m.groups()
    ret = ret.replace("static", "").strip()
    if "*" in ret:
        rk = "uintptr_t"
    elif ret in FLOAT_TYPES:
        rk = "float"
    elif ret == "void":
        rk = "void"
    else:
        rk = ret
    ps = []
    if params.strip() not in ("", "void"):
        for p in params.split(","):
            p = p.strip()
            isf = ("*" not in p) and any(re.match(r"^(const\s+)?%s\b" % t, p) for t in FLOAT_TYPES)
            ps.append(("f" if isf else "i", p))
    return {"ret": rk, "ret_text": ret, "name": name, "params": ps, "params_text": params}


PRELUDE = r"""/* Generated by tools/zeebo/asm2c.py from the SH-4 assembly of this file: do not edit. The registers of the SH-4 are
 * locals (r, f0 and f1 for the two banks of floats, fpul, T, macl), the delay slots run before their branch, and XMTRX
 * is the back bank, copied in from the shared one on entry and out on exit. */
#include <math.h>
#include <stdint.h>
#include <sh4zam/shz_xmtrx.h>
#include "zasm.h"

"""


def translate_snippet(lines):
    """the statements of a straight-line piece of assembly (for the instruction oracle), on the locals _zr, _zf0, _zf1,
    _zfpul, _zT, _zmacl; the FPSCR state must be the same at its end as at its start"""
    f = Fn("snippet", {"ret": "void", "ret_text": "void", "name": "snippet", "params": [], "params_text": ""}, lines)
    f.syms = set()
    f.data_used = set()
    f.uses_call = False
    out = f.translate(snippet=True)
    if (f.sz, f.fr) != (0, 0):
        raise Skip("snippet ends with SZ/FR changed")
    return out


def gen_function(fn_name, sig_text, asm_lines):
    sig = split_sig(sig_text)
    f = Fn(fn_name, sig, asm_lines)
    f.syms = set()
    f.data_used = set()
    f.uses_call = False
    body = f.translate()
    ints = [p for p in sig["params"] if p[0] == "i"]
    flts = [p for p in sig["params"] if p[0] == "f"]
    if len(ints) > 4 or len(flts) > 8:
        raise Skip("arguments on the stack")
    out = []
    # extern declarations for the symbols the body names
    for s in sorted(f.syms):
        out.append("extern char zsym%s[] __asm__(\"%s\");" % (s, s[1:]))
    # data blocks (jump tables and the like): constant words
    for lab in sorted(f.data_used):
        words = []
        for op, args in f.data[lab]:
            if op == ".DATA.L":
                words.append("0x%XU" % (num(args[0]) & 0xFFFFFFFF))
            elif op == ".FDATA.S":
                import struct
                words.append("0x%XU" % struct.unpack("<I", struct.pack("<f", fnum(args[0])))[0])
            else:
                raise Skip("data kind " + op)
        out.append("static const uint32_t %s[] = {%s};" % (f.dname(lab), ", ".join(words)))
    out.append("%s %s(%s)" % (sig["ret_text"], sig["name"], sig["params_text"]))
    out.append("{")
    out.append("    uintptr_t _zr[16] = {0};")
    out.append("    float _zf0[16] = {0}, _zf1[16];")
    out.append("    zasm_fpul_t _zfpul = {0};")
    out.append("    uint32_t _zmacl = 0;")
    out.append("    int _zT = 0;")
    out.append("    uint32_t _zstk[64];")
    out.append("    (void)_zmacl; (void)_zstk;")
    out.append("    zasm_xmtrx_load(_zf1);")
    for k, p in enumerate(ints):
        nm = re.findall(r"(\w+)\s*(?:\[.*\])?$", p[1])[0]
        out.append("    _zr[%d] = (uintptr_t)%s;" % (4 + k, nm))
    for k, p in enumerate(flts):
        nm = re.findall(r"(\w+)\s*$", p[1])[0]
        out.append("    _zf0[%d] = %s;" % (4 + k, nm))
    out.append("    _zr[15] = (uintptr_t)(_zstk + 64);")
    out += body
    out.append("}")
    return "\n".join(out) + "\n"


def convert_file(path, outdir):
    text = open(path).read()
    pat = re.compile(r"(?m)^#pragma inline_asm\((\w+)\)\n([^{]*)\{\n(.*?)^\}\n", re.S)
    result = []
    pos = 0
    done = 0
    dead = 0
    opened = False
    skipped = []
    for m in pat.finditer(text):
        name, sig, body = m.group(1), m.group(2).strip(), m.group(3)
        # a body in the #else of an "#ifdef NONMATCHING" is dead when NONMATCHING is defined (the port's builds): nothing to do
        before = text[:m.start()]
        last_else = before.rfind("\n#else")
        if last_else >= 0:
            opener = before.rfind("\n#ifdef NONMATCHING", 0, last_else)
            if opener >= 0 and "\n#endif" not in before[opener + 1:last_else] and "\n#if" not in before[opener + 20:last_else]:
                dead += 1
                continue
        try:
            c = gen_function(name, sig, body.splitlines())
        except Skip as e:
            skipped.append((name, str(e)))
            continue
        # the function's text becomes the C; the "#ifdef DREAMCAST" that opened its block becomes "#if 1", so the C
        # builds whether or not DREAMCAST is defined (an #else that follows is then dead)
        start = text.rfind("#ifdef DREAMCAST", pos, m.start())
        if start < 0:
            # a second body in a block this file already opened: no new #ifdef to rewrite
            gap = text[pos:m.start()]
            if opened and gap.count("\n#endif") == gap.count("\n#if"):
                result.append(text[pos:m.start()])
                result.append(c)
                pos = m.end()
                done += 1
                continue
            skipped.append((name, "no #ifdef DREAMCAST before it"))
            continue
        opened = True
        result.append(text[pos:start])
        result.append("#if 1 /* was DREAMCAST: the assembly below is C now (tools/zeebo/asm2c.py) */")
        result.append(text[start + len("#ifdef DREAMCAST"):m.start()])
        # the pragma, the signature and the braces go: gen_function wrote the whole function
        result.append(c)
        pos = m.end()
        done += 1
    if dead and not skipped and done == 0:
        return -1, skipped   # every body is in a dead branch: the file builds as it is
    if done == 0 or skipped:
        return done if not skipped else 0, skipped   # a file with a body left over is not written: it would not build
    result.append(text[pos:])
    out = PRELUDE + "".join(result)
    os.makedirs(outdir, exist_ok=True)
    open(os.path.join(outdir, os.path.basename(path)), "w").write(out)
    return done, skipped


if __name__ == "__main__":
    args = sys.argv[1:]
    outdir = "ports/zeebo/src/gen"
    if args[:1] == ["-o"]:
        outdir = args[1]
        args = args[2:]
    if not args:
        # a source that already has a hand-written body in ports/zeebo/src keeps it
        import glob
        args = [f for f in sorted(glob.glob("sdk/ninja/*.c"))
                if not os.path.exists(os.path.join("ports/zeebo/src", os.path.basename(f)))]
    if outdir == "ports/zeebo/src/gen" and os.path.isdir(outdir):
        for f in os.listdir(outdir):   # a file that no longer translates must not stay behind
            if f.endswith(".c"):
                os.remove(os.path.join(outdir, f))
    ok = 0
    written = []
    for p in args:
        n, sk = convert_file(p, outdir)
        if n > 0 and not sk:
            written.append(p)
        total_funcs = len(re.findall(r"(?m)^#pragma inline_asm", open(p).read()))
        if total_funcs == 0:
            continue
        if n == -1:
            ok += 1
            continue
        if sk or n == 0:
            print("%-50s %d/%d  %s" % (p, n, total_funcs, "; ".join("%s: %s" % x for x in sk)))
        else:
            ok += 1
    print("fully translated files: %d of %d" % (ok, len(args)))
    if outdir == "ports/zeebo/src/gen":
        with open("ports/zeebo/replaced_gen.txt", "w") as f:
            f.write("# written by tools/zeebo/asm2c.py: the sources whose assembly became C in ports/zeebo/src/gen\n")
            f.write("".join(w + "\n" for w in sorted(written)))
