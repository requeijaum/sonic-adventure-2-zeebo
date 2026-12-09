/* Hand-written njCnkEasyVertexV1 (NJD_CV_UF, NJD_CV_NF, NJD_CV_S5 and NJD_CV_S4 chunks: a point and a word that is skipped); see cnk_easy_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkEasyVertexV1.c, checked against it by tests/sh4/cases/cnkeasy.c. */
#include "cnk_easy_kernel.h"

Sint32 njCnkEasyVertexV1(struct nj_cnk_easy_work *work)
{
    return cnk_easy_vertex(work, 4, CNK_PLAIN, 0);
}
