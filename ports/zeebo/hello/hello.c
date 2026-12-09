/* hello.c: the SA2 port's Z1 bring-up applet. It runs the selftests of ported code, then 600 frames
 * on a timer, logs the uptime they took and closes. Lifecycle as the SDK's conftest sample and the
 * SA1 port's app.c: AEEClsCreateInstance -> AEEApplet_New -> EVT_APP_START. */
#include "AEEStdLib.h"
#include "AEEAppGen.h"
#include "sa2z.bid"

int selftest_prs(void);
int selftest_float(void);
int selftest_div(void);
int selftest_jump(void);
int selftest_vms(void);
int selftest_fibers(void);
int zfile_init(IShell *shell);
int zfile_selftest(void);

#define FRAMES 600
#define FRAME_MS 16

typedef struct {
    AEEApplet a;
    uint32 frame;
    uint32 start_ms;
} TSa2Z;

static void sa2z_tick(void *cx)
{
    TSa2Z *me = (TSa2Z *)cx;

    me->frame++;
    if (me->frame >= FRAMES) {
        uint32 ms = GETUPTIMEMS() - me->start_ms;

        DBGPRINTF("SA2Z frames=%d ms=%d", (int)me->frame, (int)ms);
        DBGPRINTF("SA2Z done");
        ISHELL_CloseApplet(me->a.m_pIShell, FALSE);
        return;
    }
    ISHELL_SetTimer(me->a.m_pIShell, FRAME_MS, sa2z_tick, me);
}

static boolean sa2z_event(IApplet *pi, AEEEvent ev, uint16 w, uint32 dw)
{
    TSa2Z *me = (TSa2Z *)pi;

    (void)w;
    (void)dw;
    switch (ev) {
    case EVT_APP_START:
        DBGPRINTF("SA2Z start");
        DBGPRINTF("SA2Z selftest prs=%d float=%d div=%d jump=%d vms=%d fibers=%d", selftest_prs(), selftest_float(), selftest_div(),
                  selftest_jump(), selftest_vms(), selftest_fibers());
        DBGPRINTF("SA2Z zfile init=%d selftest=%d", zfile_init(me->a.m_pIShell), zfile_selftest());
        me->frame = 0;
        me->start_ms = GETUPTIMEMS();
        ISHELL_SetTimer(me->a.m_pIShell, FRAME_MS, sa2z_tick, me);
        return TRUE;
    case EVT_APP_STOP:
        ISHELL_CancelTimer(me->a.m_pIShell, sa2z_tick, me);
        return TRUE;
    case EVT_APP_NO_SLEEP:
        return TRUE;
    default:
        return FALSE;
    }
}

int AEEClsCreateInstance(AEECLSID id, IShell *sh, IModule *mod, void **obj)
{
    *obj = NULL;
    if (id == AEECLSID_SA2Z &&
        AEEApplet_New(sizeof(TSa2Z), id, sh, mod, (IApplet **)obj, (AEEHANDLER)sa2z_event, NULL) == TRUE) {
        return AEE_SUCCESS;
    }
    return EFAILED;
}
