/* Host side of the oracle cases that need XMTRX: load it from 16 floats, column by column (the order ldmtrx takes). */
#include <sh4zam/shz_xmtrx.h>

void oracle_set_xmtrx(const float *m)
{
    shz_xmtrx_load_4x4((const shz_mat4x4_t *)m);
}

/* debug counters zasm.h bumps on each XMTRX load (ta_zeebo.c owns them on the Zeebo) */
unsigned zasm_dbg_loads, zasm_dbg_zero, zasm_dbg_ident;
