/* Zeebo's machine.h. It shadows sdk/include/machine.h, whose intrinsics are SH-4 instructions
 * (stc/ldc on SR and FPSCR, FTRV, FSCA, TAS, PREF). Each stand-in below marks a decision the
 * port still owes; the first cut is the plain one. Math goes to SH4ZAM's software back end. */
#ifndef MACHINE_H
#define MACHINE_H

#include <zam.h>
#include <sh4zam/shz_scalar.h>
#include <sh4zam/shz_trig.h>
#include <sh4zam/shz_vector.h>
#include <sh4zam/shz_xmtrx.h>

/* interrupts: the applet runs in one thread, so the mask is a stub for now */
#define SR_IMASK_SHIFT 4
#define SR_IMASK_BITS 0xf
static inline void _builtin_set_imask(int mask) { (void)mask; }
static inline int _builtin_get_imask(void) { return 0; }
static inline void *_builtin_get_vbr(void) { return (void *)0; }
#define set_imask(mask) _builtin_set_imask(mask)
#define get_imask() _builtin_get_imask()
#define get_vbr() _builtin_get_vbr()
#define IMASK_ALL 15

/* FPSCR is the SH-4's: the ARM1136 here has no VFP, so floats are library calls */
#define _builtin_set_fpscr(cr) ((void)(cr))
#define _builtin_get_fpscr() 0
#define set_fpscr(cr) _builtin_set_fpscr(cr)
#define get_fpscr() _builtin_get_fpscr()
#define FPSCR_DN 0x40000
#define FPSCR_PR 0x80000

static inline void _builtin_fsca(long angle, float *sinv, float *cosv)
{
    shz_sincos_t pair = shz_sincosu16((uint16_t)angle);

    *sinv = pair.sin;
    *cosv = pair.cos;
}
#define _builtin_fsrra shz_inv_sqrtf
#define fsca(angle, sinv, cosv) _builtin_fsca(angle, sinv, cosv)
#define fsrra(x) _builtin_fsrra(x)

static inline void _builtin_ld_ext(float (*mx)[4]) { shz_xmtrx_load_unaligned_4x4((float *)mx); }
static inline void _builtin_st_ext(float (*mx)[4]) { shz_xmtrx_store_unaligned_4x4((float *)mx); }
static inline void _builtin_ftrv(float *vec1, float *vec2)
{
    shz_vec4_t v = shz_xmtrx_transform_vec4(shz_vec4_deref(vec1));

    vec2[0] = v.x;
    vec2[1] = v.y;
    vec2[2] = v.z;
    vec2[3] = v.w;
}
#define ld_ext(mx) _builtin_ld_ext(mx)
#define st_ext(mx) _builtin_st_ext(mx)
#define ftrv(vec1, vec2) _builtin_ftrv(vec1, vec2)

/* TAS: set bit 7 and report whether the byte was zero (one thread, so no atomic needed yet) */
static inline int _builtin_tas(char *addr)
{
    int was_zero = *addr == 0;

    *addr |= (char)0x80;
    return was_zero;
}
#define tas(addr) _builtin_tas(addr)

static inline void _builtin_prefetch(void *p) { (void)p; }
#define prefetch(p) _builtin_prefetch(p)
#define _builtin_trapa(vector) ((void)0)
#define trapa(vector) _builtin_trapa(vector)

#define _builtin_sqrtf __builtin_sqrtf
#define _builtin_fabsf __builtin_fabsf
/* not __builtin_strcpy/strcmp: sdk/runtime's strcpy and strcmp are made of them, and the compiler turns the call back into a
 * call of the function itself */
static inline char *_builtin_strcpy(char *d, const char *s)
{
    char *r = d;

    while ((*d++ = *s++) != 0) {
    }
    return r;
}

static inline int _builtin_strcmp(const char *a, const char *b)
{
    const signed char *l = (const signed char *)a;
    const signed char *r = (const signed char *)b;

    while (*l && *l == *r) {
        l++;
        r++;
    }
    return *l - *r;
}
#endif
