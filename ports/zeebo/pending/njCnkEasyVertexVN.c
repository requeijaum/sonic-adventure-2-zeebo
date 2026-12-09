/* Hand-written njCnkEasyVertexVN (NJD_CV_VN chunks: a point and a normal); see cnk_easy_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkEasyVertexVN.c, checked against it by tests/sh4/cases/cnkeasy.c. */
#include "cnk_easy_kernel.h"

Sint32 njCnkEasyVertexVN(struct nj_cnk_easy_work *work)
{
    return cnk_easy_vertex(work, 6, CNK_LIT, 0);
}
