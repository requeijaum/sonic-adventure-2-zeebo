/* Zeebo bodies for the assembly src/system/cache.c leaves out under ZEEBO (#pragma asm, SH-4):
 * cache_empty and matrix_load_parent. Read from the assembly. */
#include <ninja.h>
#include "system/cache.h"

/* the asm empties the SH-4's operand cache (CCR.ORA set, then each line's address-array word
 * written with 0 under a masked SR). the ARM1136's data cache has nothing like it to empty, and
 * the game needs it for nothing but the SH-4's cache-as-RAM use, so this does nothing. where
 * the port needs a clean of the data cache (a DMA, a texture upload), it does that at the site */
void cache_empty(void)
{
}

/* XMTRX = the matrix one slot below the current one on Ninja's stack (64 bytes back: FMOV pairs
 * into XD0..XD14), and TRUE */
Bool matrix_load_parent(void)
{
    shz_xmtrx_load_unaligned_4x4((const float *)(_nj_current_matrix_ptr_ - 1));
    return TRUE;
}
