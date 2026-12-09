/* Hand-written njCnkSimpleVertexVNNF (NJD_CV_VN_NF chunks, weighted); see cnk_simple_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkSimpleVertexVNNF.c, checked against it by tests/sh4/cases/cnksimple.c. */
#include "cnk_simple_kernel.h"

Sint32 njCnkSimpleVertexVNNF(struct nj_cnk_simple_work *work, Sint32 head)
{
    return cs_vertex_nf(work, head);
}
