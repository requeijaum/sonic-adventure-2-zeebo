# softfloat_arm.S — hand-tuned ARMv6 soft-float helpers (pending, not wired in)

`ports/zeebo/pending/softfloat_arm.S` replaces the libgcc single-precision helpers that are 52 % of the executed instructions in
City Escape. ARM state, ARM1136J-S (`-march=armv6`), no VFP, IEEE-754 binary32, round-to-nearest-even, **exact** denormals / inf / NaN
(no flush-to-zero; a NaN result is the default quiet NaN `0x7FC00000`, input NaN payloads are not propagated).
Same symbols and the same calling convention as libgcc (the `cf*` routines return flags and preserve every register except ip/lr/cpsr;
unlike libgcc's `__aeabi_cfrcmple` they also leave r0/r1 unswapped).

Symbols (every global of the four libgcc members it replaces, nothing more, nothing less): `__aeabi_fadd/fsub/frsub`, `__addsf3/__subsf3`,
`__aeabi_fmul`, `__mulsf3`, `__aeabi_fdiv`, `__divsf3`, `__aeabi_fcmplt/le/gt/ge/eq`, `__aeabi_cfcmple/cfcmpeq/cfrcmple`,
`__cmpsf2/__eqsf2/__nesf2/__ltsf2/__lesf2/__gtsf2/__gesf2`, `__aeabi_i2f/ui2f/l2f/ul2f`, `__floatsisf/__floatunsisf/__floatdisf/__floatundisf`,
`__aeabi_f2iz/__fixsfsi`. Not replaced (still libgcc): `__aeabi_fcmpun/__unordsf2`, `__aeabi_f2uiz`, `__aeabi_fneg`, the double-precision set.
Size: 3 572 bytes of `.text` (+ a 512-byte seed table inside it) against 1 812 for the replaced libgcc members. No literal pool, no
relocation (the table is reached with `adr`), no stack use on the fast paths.

## How the fast paths are short

* **fmul (26)**: the exponent fields are read with `and rX, ip(=255), r0, lsr #23` and the zero/255 test rides on the flags (libgcc's trick);
  `UMULL` of A = `(a<<8)|1<<31` by B = `(b&0xFFFFFF)|1<<23` leaves the 24-bit mantissa in RdHi and the whole rounding remainder in RdLo
  (guard bit = bit 31), so round-to-nearest-even is `movs/sbcs/adc` (`SBCS` with C = lsb leaves "remainder > half, or == half and lsb odd" in
  the carry), the exponent carry is folded with `sbc`, and sign/exponent/mantissa/round-up are one integer sum. Over/underflow is detected
  after the multiply (`cmp/bhs`) and goes through the generic packer.
* **fadd/fsub (29–34 same sign, 36 opposite sign far, 45 cancelling)**: ordering by exponent with three conditional `eor`; the smaller mantissa goes into a
  64-bit `hi:lo` with register-specified shifts (counts ≥ 32 give 0, which only drops bits far below half an ulp); same sign: one
  add + one carry test; opposite sign: 64-bit subtract, 1-bit normalisation for d ≥ 2, `CLZ` for d ≤ 1, exact cancellation → +0.
* **fdiv (55)**: 128-entry seed table (an under-estimate of 1/Y) + 2 Newton–Raphson steps with `UMULL`; `q = floor(A·2²⁵/B)` is then corrected
  once from the exact 32-bit remainder (`mul/rsb`), which makes the rounding exact (checked exhaustively over all 2²³ divisors in
  `tests/softfloat/divmodel.c`; `UMULL` is used 7 times).
* **compares (13, eq/ne 7)**: sign-magnitude on the raw bits, NaN pre-check (5 instructions), then 2 branches by sign; `==`/`!=` compare the bits first.
* **i2f 14, f2iz 5 (|x| < 1) … 12** (f2iz is libgcc's already minimal sequence: same count).
* Everything unusual (zero, denormal, inf, NaN, extreme exponents) branches to a slow path that is exact but not optimised; the common
  zero-operand cases (`x+0`, `x*0`) have short exits.

## Dynamic instruction counts (qemu-system-arm, `-accel tcg,one-insn-per-tb=on -d exec`: one logged line per executed instruction, conditionally
skipped ones included — the same method as `armdyn.sh`; average over 64 calls of the helper, pc inside the helper only; `make count`)

| class | libgcc | new | change |
|---|---:|---:|---:|
| fadd same sign, exp diff 0–2 | 44.2 | 33.6 | −24 % |
| fadd same sign, exp diff 3–23 | 40.8 | 29.0 | −29 % |
| fadd opposite sign, exp diff 2–23 (no cancellation) | 41.1 | 36.0 | −12 % |
| fadd opposite sign, exp diff 0–1 (cancellation) | 51.7 | 45.0 | −13 % |
| fadd mixed signs, nearby exponents | 43.5 | 34.5 | −21 % |
| fsub mixed signs, nearby exponents | 43.8 | 35.6 | −19 % |
| fadd x + 0.0 | 15.0 | 11.0 | −27 % |
| fmul normal × normal | 28.0 | 26.0 | −7 % |
| fmul x × 0.0 | 16.0 | 16.0 | 0 % |
| fdiv normal / normal | 115.0 | 55.0 | −52 % |
| fcmplt / le / gt / ge | 27–31 | 13.0–13.4 | −52…−58 % |
| fcmpeq (unequal) | 27.0 | 7.0 | −74 % |
| __nesf2 (unequal) | 15.0 | 7.0 | −53 % |
| __ltsf2 / __gesf2 | 16.0 | 14.0–14.5 | −10 % |
| __aeabi_cfcmple | 21.0 | 11.0–11.4 | −46…−48 % |
| __aeabi_i2f | 32.0 | 14.0 | −56 % |
| __aeabi_f2iz | 7.1 | 7.1 | 0 % |

Goals vs result: **fmul 26 (goal ≤ ~25: missed by one; libgcc's measured fast path here is 28, not 39 — the 39 includes the slow tails)**;
**fadd 29–34 same sign / 34.5 mixed (goal ≤ ~32: met only for far same-sign adds)**; **compares 13 (goal ≤ ~8: missed; 7 for eq/ne)**.
Rough effect on the City Escape mix (estimate from the class averages above and the profile shares fadd 21.6 %, fmul 21.3 %, rest of the soft
float ≈ 9 %): ≈ −5 % of all executed instructions from fadd, −1.5 % from fmul, ≈ −4 % from div/compares/nesf2, i.e. about **−10 % of all instructions
(≈ −20 % of the soft-float instructions)**. That is an extrapolation, not a measurement: the real operand mix (zeros, cancellations) is unknown here.

## Validation (everything bit-exact; run on the Ryzen under qemu-system-arm, `ports/zeebo/tests/softfloat/`)

* `make check PAIRS=112000000 JOBS=8`: **112 M operand pairs × 25 operations** (add, sub, rsub, mul, div, fcmplt/le/gt/ge/eq, __lt/le/gt/ge/eq/ne/cmpsf2,
  cfcmple/cfcmpeq/cfrcmple incl. register preservation, i2f, ui2f, l2f, ul2f, f2iz): the guest runs the new code and libgcc side by side and compares; the
  host (x86 SSE, no FTZ/DAZ, `-ffp-contract=off`) hashes the same stream; **0 mismatches, hashes equal** (NaN results compared as "is NaN").
  The stream mixes raw bit patterns, wide/narrow exponents, zeros/inf/NaN/denormals, all-ones/one-bit/trailing-zero (tie-prone) mantissas, derived
  pairs (nearly equal → cancellation, d = 0/1/2…), and products/quotients at the over/underflow edges (2 M pairs ≈ 160 k denormal products, 130 k overflows, 90 k NaNs).
* `make sweep JOBS=8`: all 2²³ mantissas of b × 8 hard mantissas of a for mul, div, add, sub, add-opposite with varying exponents (335 M operations): 0 mismatches.
* `make exhaustive JOBS=8`: **every one of the 2³² inputs** of i2f, ui2f and f2iz: 0 mismatches.
* `make divmodel`: the fdiv reciprocal is exact (q off by 0 or 1 before the correction) for all 2²³ divisors.
* Mutation check: four deliberate bugs (Newton bias removed, carry exponent, normalisation shift, zero test) are each caught within 40 000 pairs.
* `make link-check`: objects of the port compiled with the armdyn flags + `softfloat_arm.o` linked as `link_resident.sh` does: 0 duplicate definitions,
  and none of `_arm_addsubsf3/_arm_muldivsf3/_arm_cmpsf2/_arm_fixsfsi/_arm_mulsf3` is pulled from libgcc.a any more.

## Wiring (minimal change; nothing is wired yet)

1. `git mv ports/zeebo/pending/softfloat_arm.S ports/zeebo/src/softfloat_arm.S` (keeps working unchanged: no prefix is the default).
2. The object must come **before** `libgcc.a` on the link line: archive members are only pulled for symbols that are still undefined, so the order is the whole mechanism
   (after libgcc you would get "multiple definition"):
   * `ports/zeebo/Makefile`: add `$(BUILD)/softfloat_arm.o` to `OBJS` and the rule
     `$(BUILD)/softfloat_arm.o: $(SRC)/src/softfloat_arm.S | $(BUILD)` / `@$(CC) $(ARCH) -c -o $@ $<` (same as `setjmp_zeebo.o`); `LDLIBS` already comes last.
   * `tools/zeebo/link_resident.sh`: add the assembled `softfloat_arm.o` (`arm-none-eabi-gcc $CF -c`) to the `arm-none-eabi-ld` line, before the libgcc path.
   * `tools/zeebo/gen_ovl.py` / `link_programs.py`: no change — the overlays resolve `__aeabi_*` from the resident through `--just-symbols=resident`, so they use the resident's
     copy as soon as the resident defines it (their own `libgcc` argument only supplies what the resident lacks).
3. Re-run `link_census.py` (the "libgcc (soft-float)" group should shrink to `__aeabi_fcmpun`/`f2uiz`/… if used) and the acceptance gates of `docs/zeebo/OTIMIZACAO-PENDENTE.md` P1
   (same TA frame, `tools/novfp.sh` = 0 VFP, timer-fire count at 300 virtual seconds vs 4433/4457, soak).

## Not verified / caveats

* Real ARM1136 cycles: only instruction counts were measured (the guest clock counts instructions). `UMULL` is 2–3 cycles on ARM1136 with result interlocks, `UMULL` +
  conditional chains are not scheduled for the 8-stage pipeline, the `adr`/table load and the branchy add/sub paths (carry, sign split) can mispredict; `fdiv` has 7 `UMULL`s in a dependent chain.
* The code uses `UMULL RdLo, RdHi, Rm, Rs` with RdHi = Rm or Rs (fmul) and `SBCS/ADC` carry tricks; qemu executes them as specified for ARMv6 (and GCC itself emits overlapped
  `umull` for `-march=armv6`), but this was not run on silicon.
* No test of the whole game: the end-to-end effect (zeebx timer fires, image hash) is untested; the table of the estimate above is an extrapolation.
* The mod's linker script puts the 512-byte seed table in `.text` (read-only data inside executable memory); not checked against the BREW module loader's section rules.
* fdiv/fmul/fadd results for **NaN inputs** return the default quiet NaN, not the input payload (x86 also differs here); sNaN does not raise anything.
