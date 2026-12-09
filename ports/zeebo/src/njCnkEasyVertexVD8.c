/* Hand-written njCnkEasyVertexVD8 (NJD_CV_D8 chunks: a point and an ARGB word); see cnk_easy_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkEasyVertexVD8.c, checked against it by tests/sh4/cases/cnkeasy.c. */
#include "cnk_easy_kernel.h"

Sint32 njCnkEasyVertexVD8(struct nj_cnk_easy_work *work)
{
    return cnk_easy_vertex(work, 4, CNK_D8, 3);
}
