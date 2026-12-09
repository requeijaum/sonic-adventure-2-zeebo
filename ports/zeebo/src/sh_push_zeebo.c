/* Zeebo bodies for sdk/sofdec/sh_push.src (SH-4): UTY_PushFr and UTY_PopFr save and restore FR12 to FR15 and
 * the other FPU bank around DCTAFZ_DenseCbp. The ARM1136 here has no FPU registers to save (soft float), and
 * Sofdec's MPEG decoder itself is replaced by the port's video path, so these do nothing. */
#include <sofdec.h>

void UTY_PushFr(struct mpv_fpu_save *area)
{
    (void)area;
}

void UTY_PopFr(struct mpv_fpu_save *area)
{
    (void)area;
}
