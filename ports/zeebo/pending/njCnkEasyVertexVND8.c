/* Hand-written njCnkEasyVertexVND8 (NJD_CV_VN_D8 chunks: a point, a normal (skipped) and an ARGB word); see cnk_easy_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkEasyVertexVND8.c, checked against it by tests/sh4/cases/cnkeasy.c. */
#include "cnk_easy_kernel.h"

Sint32 njCnkEasyVertexVND8(struct nj_cnk_easy_work *work)
{
    return cnk_easy_vertex(work, 7, CNK_D8, 6);
}
