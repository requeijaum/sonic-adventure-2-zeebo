/* Hand-written njCnkSimpleVertexV (NJD_CV chunks: a point); see cnk_simple_kernel.h. Replaces the SH-4
 * assembly of sdk/ninja/njCnkSimpleVertexV.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexV(struct nj_cnk_simple_work *work)
{
    return cs_vertex(work, 3, CS_PLAIN, 0, 0);
}
