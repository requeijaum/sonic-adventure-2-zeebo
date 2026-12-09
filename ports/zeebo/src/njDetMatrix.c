/* Zeebo replacement for sdk/ninja/njDetMatrix.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the asm takes the 4x4 determinant by 2x2 minors (about 30 products), from m's 16 floats, or
 * from XMTRX where m is null. the determinant doesn't change under transposition, so SH4ZAM's
 * 4x4 determinant serves for the row/column layout. the order of the sums differs from the
 * asm's, so the last bits may differ (not checked against SH-4 output) */
Float njDetMatrix(NJS_MATRIX *m)
{
    shz_mat4x4_t mat;

    if (m == NULL) {
        shz_xmtrx_store_unaligned_4x4((float *)&mat);
    } else {
        memcpy(&mat, *m, sizeof(mat));
    }
    return shz_mat4x4_determinant(&mat);
}
