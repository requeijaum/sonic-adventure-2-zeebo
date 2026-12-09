/* Hand-written njCnkEasyVertexVN1 (NJD_CV_VN_UF, _S5, _S4 and _IN chunks: a point, a normal and a word that is skipped); see cnk_easy_kernel.h. Replaces the SH-4 assembly of
 * sdk/ninja/njCnkEasyVertexVN1.c, checked against it by tests/sh4/cases/cnkeasy.c. */
#include "cnk_easy_kernel.h"

Sint32 njCnkEasyVertexVN1(struct nj_cnk_easy_work *work)
{
    return cnk_easy_vertex(work, 7, CNK_LIT, 0);
}
