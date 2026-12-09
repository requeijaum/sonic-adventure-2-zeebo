/* Zeebo's force-include (-include) for the whole ARM build. The shadow headers beside it (machine.h,
 * zam.h) stand in for the SH-4 intrinsics; this file holds what no header of the tree can. */
#ifndef ZEEBO_PRELUDE_H
#define ZEEBO_PRELUDE_H

/* one thread: SH4ZAM's XMTRX is a plain static, not a pthread key */
#define SHZ_TLS_MODEL SHZ_TLS_DISABLED

/* the libm SH4ZAM's software back end calls: the tree's sdk/include/math.h shadows <math.h> and
 * declares none of them. the port supplies them (soft-float, so they are the cost to watch) */
float sqrtf(float), sinf(float), cosf(float), tanf(float), fabsf(float), floorf(float);
float ceilf(float), truncf(float), roundf(float), logf(float), log2f(float), expf(float);
float cbrtf(float), atanf(float), asinf(float), acosf(float), atan2f(float, float);
float powf(float, float), hypotf(float, float), fmodf(float, float), copysignf(float, float);

#endif
