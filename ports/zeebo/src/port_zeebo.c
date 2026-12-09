/* Zeebo's engine hooks: the symbols engine/dc/port.h and engine/dc/crash.h declare, which the
 * tree's headers and sources call. On the Dreamcast engine/dc supplies them (a 16:9 mode, a
 * 60 fps split, a crash screen, a readout drawn by chord). The Zeebo's first version is the
 * plain one: 4:3, no chord, no crash screen, pacing left to the applet's loop. Each stub names
 * what a later step replaces it with. */
#include <ninja.h>

/* the pad chord (L+R+d-pad) is the Dreamcast build's debug readout: nothing to read */
void port_pad(void)
{
}

/* SAVE_WIDE and SAVE_FAST are bits of save_data.status that only the 16:9 and 60 fps toggles
 * use. with no toggles the bits stay as the save had them */
void port_store(Uint8 *flags)
{
    (void)flags;
}

void port_load(Uint8 flags)
{
    (void)flags;
}

/* frame pacing and the readout: the applet's loop paces, and there is no readout yet */
int present_first;

void frame_begin(void)
{
}

void frame_end(Uint32 wait, int late)
{
    (void)wait;
    (void)late;
}

void port_blank(void)
{
}

int port_blank_rate(void)
{
    return 60;
}

/* 4:3 only: no pillarbox, no squeeze, x stays where the 2D draw puts it */
Int port_wide;
Int port_pillarbox;
Float port_wide_anchor;
Float port_view_aspect = 1.0F;

Float port_view_x(Float x)
{
    return x;
}

Float port_wide_x(Float x)
{
    return x;
}

Int port_wide_squeezes(void)
{
    return 0;
}

Int port_wide_covers(const Float *x, Int count, Int stride)
{
    (void)x;
    (void)count;
    (void)stride;
    return 0;
}

void wide_apply(void)
{
}

void wide_end(void)
{
}

/* the Dreamcast's crash screen hooks interrupts and the exception vector: the applet's own
 * fault handling replaces both */
void crash_install(void)
{
}

void crash_remove(void)
{
}

/* where the game can't go on (a sound driver that won't start, a missing file): the Dreamcast
 * draws a screen and masks every interrupt. here it stops in place; the applet's log should
 * say what and name before this loops */
extern void zeebo_log_stop(const char *what, const char *name, unsigned number) __attribute__((weak));
extern void zeebo_game_yield(void) __attribute__((weak));

void port_stop(const char *what, const char *name, Uint32 number)
{
    if (zeebo_log_stop) {
        zeebo_log_stop(what, name, number);
    }
    for (;;) {
        if (zeebo_game_yield) {
            zeebo_game_yield();
        }
    }
}

extern void zeebo_note(const char *what, unsigned value);

void zeebo_asm_trap(unsigned target)
{
    zeebo_note("SA2G asm call target", target);
    for (;;) {
        if (zeebo_game_yield) {
            zeebo_game_yield();
        }
    }
}
