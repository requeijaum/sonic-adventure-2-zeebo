/* Hand-written njCnkSimpleVertexVND8 (NJD_CV_VN_D8 chunks: a point, a normal and an ARGB word); see cnk_simple_kernel.h. Replaces the SH-4
 * assembly of sdk/ninja/njCnkSimpleVertexVND8.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexVND8(struct nj_cnk_simple_work *work)
{
    return cs_vertex(work, 7, CS_LIT_D8, 6, 0);
}
