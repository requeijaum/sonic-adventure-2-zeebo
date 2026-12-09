/* Zeebo (ARM1136J-S, no VFP) stand-ins for the SH-4 intrinsics that sdk/include/machine.h and
 * ninja.h define only under DREAMCAST. Force-included into every source of the ARM build
 * (-include), so the tree's headers stay as they are. Math goes through SH4ZAM's portable
 * software back end, which its headers select off the SH-4 without any switch. This is a
 * first cut: a stub here stands for a decision still to take (interrupt mask, prefetch, TAS),
 * and arm_census.py measures what still fails with it. */
#ifndef ZEEBO_PRELUDE_H
#define ZEEBO_PRELUDE_H

/* one thread: SH4ZAM's XMTRX is a plain static, not pthread's key */
#define SHZ_TLS_MODEL SHZ_TLS_DISABLED
/* the libm SH4ZAM's software back end calls: the tree's sdk/include/math.h shadows <math.h>
 * and declares none of them. the port supplies them (soft-float, so they are the cost to watch) */
float sqrtf(float), sinf(float), cosf(float), tanf(float), fabsf(float), floorf(float);
float ceilf(float), truncf(float), roundf(float), logf(float), log2f(float), expf(float);
float cbrtf(float), atanf(float), asinf(float), acosf(float), atan2f(float, float);
float powf(float, float), hypotf(float, float), fmodf(float, float), copysignf(float, float);
#include <sh4zam/shz_sh4zam.h>

#define _builtin_sqrtf __builtin_sqrtf
#define _builtin_fabsf __builtin_fabsf

/* interrupts: the BREW applet runs in one thread, so the mask is a stub */
static inline void _builtin_set_imask(int mask) { (void)mask; }
static inline int _builtin_get_imask(void) { return 0; }
static inline void *_builtin_get_vbr(void) { return (void *)0; }
#define _builtin_set_fpscr(cr) ((void)(cr))
#define _builtin_get_fpscr() 0

static inline void _builtin_fsca(long angle, float *sinv, float *cosv)
{
    shz_sincos_t pair = shz_sincosu16((uint16_t)angle);

    *sinv = pair.sin;
    *cosv = pair.cos;
}
#define _builtin_fsrra shz_inv_sqrtf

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

static inline int _builtin_tas(char *addr)
{
    int was_zero = *addr == 0;

    *addr |= (char)0x80;
    return was_zero;
}
static inline void _builtin_prefetch(void *p) { (void)p; }
#define _builtin_trapa(vector) ((void)0)

int _slow_strcmp1(const char *s1, const char *s2);
int _quick_strcmp1(const char *s1, const char *s2);
#define _builtin_strcpy __builtin_strcpy
#define _builtin_strcmp __builtin_strcmp

#endif
