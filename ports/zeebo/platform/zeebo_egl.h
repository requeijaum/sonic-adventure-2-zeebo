/* From the SA1 port's platform/brew_egl.h (same author), names changed to zeebo_egl_*. */
/* sa1hello — contexto EGL + superficie de janela no BREW.
 *
 * Bring-up pelo caminho do Developer Guide sec. 7.3 (wrappers EGL_1x/GLES_1x,
 * nao o IGL legado): EGL_Init, depois GLES_Init; display do EGL e o IDisplay
 * do console; janela e o DIB do bitmap do painel; um unico contexto para a
 * vida do applet (o driver nao suporta multiplos).
 */

#ifndef ZEEBO_BREW_EGL_H
#define ZEEBO_BREW_EGL_H

#include "AEE.h"
#include "AEEShell.h"
#include "AEEDisp.h"
#include "gles/egl.h"

typedef struct _TZeeboEgl
{
    EGLDisplay display;
    EGLSurface surface;
    EGLContext contexto;
    int        largura;   /* medido do device, nao assumido */
    int        altura;
} TZeeboEgl;

boolean zeebo_egl_iniciar(TZeeboEgl* g, IShell* shell, IDisplay* tela);
void    zeebo_egl_encerrar(TZeeboEgl* g);
void    zeebo_egl_swap(TZeeboEgl* g);
int     zeebo_egl_get_dynres(void);
int     zeebo_egl_set_dynres(int pct);
void    zeebo_egl_set_swap_interval(int interval);

#endif /* ZEEBO_BREW_EGL_H */
