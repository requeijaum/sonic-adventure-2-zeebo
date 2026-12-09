/* Hand-written njCnkEasyVertexV (NJD_CV chunks: a point); see cnk_easy_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkEasyVertexV.c, checked against it by tests/sh4/cases/cnkeasy.c. */
#include "cnk_easy_kernel.h"

Sint32 njCnkEasyVertexV(struct nj_cnk_easy_work *work)
{
    return cnk_easy_vertex(work, 3, CNK_PLAIN, 0);
}
