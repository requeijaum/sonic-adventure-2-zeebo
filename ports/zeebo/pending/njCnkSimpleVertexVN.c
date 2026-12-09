/* Hand-written njCnkSimpleVertexVN (NJD_CV_VN chunks: a point and a normal (counts z < 1)); see cnk_simple_kernel.h. Replaces the SH-4
 * assembly of sdk/ninja/njCnkSimpleVertexVN.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexVN(struct nj_cnk_simple_work *work)
{
    return cs_vertex(work, 6, CS_LIT, 0, 1);
}
