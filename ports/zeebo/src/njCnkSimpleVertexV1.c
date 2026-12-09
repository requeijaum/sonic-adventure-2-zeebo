/* Hand-written njCnkSimpleVertexV1 (NJD_CV_1 chunks: a point and a word the asm skips); see cnk_simple_kernel.h. Replaces the SH-4
 * assembly of sdk/ninja/njCnkSimpleVertexV1.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexV1(struct nj_cnk_simple_work *work)
{
    return cs_vertex(work, 4, CS_PLAIN, 0, 0);
}
