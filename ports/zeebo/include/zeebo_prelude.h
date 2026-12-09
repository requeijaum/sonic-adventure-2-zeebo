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

/* the DC's main RAM (16 MB at 0x8c000000, seen again at 0x0c000000) is an array (heap_zeebo.c), the last of the module's .bss
 * (ports/zeebo/elf2mod_sa2.x): ZA() turns a fixed address of the game into an address in it, and stays a link-time constant, so
 * static initializers can use it and the names the game keeps at fixed addresses (config/PROGRAM/symbols.txt) can be defined as
 * zeebo_ram + offset by the linker. The game tells a file offset from a pointer by "below 0x0c000000" (relocate.c, player.c);
 * here by "below the array", which lies above any offset because the whole module precedes it (ZEEBO_FILE_OFFSET_LIMIT). */
#ifndef __ASSEMBLER__
#include <stdint.h>
/* bring-up: which step of a long routine the game reaches (the applet cannot see inside the game's fiber) */
void zeebo_note(const char *what, unsigned value);
/* the translated assembler's computed call met a target it has no case for: report it, stop (port_zeebo.c) */
void zeebo_asm_trap(unsigned target) __attribute__((noreturn));
#define ZEEBO_BOOT_NOTE(n) zeebo_note("SA2G boot step", (n))
extern unsigned char zeebo_ram[0x1000000];
#define ZA_REAL(a) ((uintptr_t)&zeebo_ram[(uintptr_t)(a) & 0x00FFFFFFu])
#define ZA(a) ZA_REAL(a)
#define ZA_OFF(a) ZA_REAL(a)   /* already a constant: the static initializers that use it need no rebase */
#define ZEEBO_REBASE(v) ((void)0)
#define ZEEBO_FILE_OFFSET_LIMIT ((uintptr_t)zeebo_ram)
#endif
