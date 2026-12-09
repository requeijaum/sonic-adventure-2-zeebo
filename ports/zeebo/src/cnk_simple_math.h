/* Fixed-point helpers (cnk_simple_math.c) for what libgcc's soft float does by repetition. */
#ifndef CNK_SIMPLE_MATH_H
#define CNK_SIMPLE_MATH_H
#include <stdint.h>
uint32_t cs_rcp(float z);     /* bits of 1/z, within 1 ulp; zero, denormal, inf, NaN and out-of-range results are 1.0F / z */
uint32_t cs_pow17(float d);   /* bits of d^17 (as four squarings and a product do), flushing a denormal result */
#endif
