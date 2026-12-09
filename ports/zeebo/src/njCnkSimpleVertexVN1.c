/* Hand-written njCnkSimpleVertexVN1 (NJD_CV_VN_1 chunks: a point, a normal and a word the asm skips); see cnk_simple_kernel.h. Replaces the SH-4
 * assembly of sdk/ninja/njCnkSimpleVertexVN1.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexVN1(struct nj_cnk_simple_work *work)
{
    return cs_vertex(work, 7, CS_LIT, 0, 0);
}
