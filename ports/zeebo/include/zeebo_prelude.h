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

/* the DC's main RAM (16 MB at 0x8c000000, seen again at 0x0c000000) is a block the applet takes from BREW's heap at start-up
 * (sa2g_start): ZA() turns a fixed address of the game into an address in it. it is not .bss because the game tells a file
 * offset from a pointer by "below 0x0c000000" (relocate.c, player.c): the module's own addresses are low, BREW's heap
 * (0x10000000 up) is above. so ZA() is no constant: static initializers that used it are set by ports/zeebo/src/areas_zeebo.c */
#ifndef __ASSEMBLER__
#include <stdint.h>
/* bring-up: which step of a long routine the game reaches (the applet cannot see inside the game's fiber) */
void zeebo_note(const char *what, unsigned value);
#define ZEEBO_BOOT_NOTE(n) zeebo_note("SA2G boot step", (n))
extern unsigned char *zeebo_ram;
#define ZA_REAL(a) ((uintptr_t)zeebo_ram + ((uintptr_t)(a) & 0x00FFFFFFu))
#define ZA(a) ZA_REAL(a)
/* the offset alone, a constant: for static initializers, which a zeebo_rebase_*() then moves into the block */
#define ZA_OFF(a) ((uintptr_t)(a) & 0x00FFFFFFu)
#define ZEEBO_REBASE(v) ((v) = (__typeof__(v))((uintptr_t)(v) + (uintptr_t)zeebo_ram))
#endif
