/* Hand-written njCnkSimpleVertexVD8 (NJD_CV_D8 chunks: a point and an ARGB word); see cnk_simple_kernel.h. Replaces the SH-4
 * assembly of sdk/ninja/njCnkSimpleVertexVD8.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexVD8(struct nj_cnk_simple_work *work)
{
    return cs_vertex(work, 4, CS_D8, 3, 0);
}
