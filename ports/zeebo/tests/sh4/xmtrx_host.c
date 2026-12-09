/* Host side of the oracle cases that need XMTRX: load it from 16 floats, column by column (the order ldmtrx takes). */
#include <sh4zam/shz_xmtrx.h>

void oracle_set_xmtrx(const float *m)
{
    shz_xmtrx_load_4x4((const shz_mat4x4_t *)m);
}
