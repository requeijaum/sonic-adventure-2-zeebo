/* Zeebo stand-ins for Dreamcast hardware services with nothing behind them here: the boot ROM's flash (the console's
 * settings and the flash save file system fm.c builds on it), the VMU's LCD blit, and the maple bus semaphore. The
 * flash reports failure on every call, which the flash manager turns into an error the game already handles (no flash
 * to save to); the settings the game would read from it come from kcfg_zeebo.c. Input is the platform layer's. */
#include <sg_xpt.h>
#include <shinobi.h>
#include <boot_flash.h>
#include <mpeg_synth.h>

Sint32 syBtFlGetInfo(Sint32 part, SY_BT_FL_BLKINFO *info)
{
    (void)part;
    (void)info;
    return BOOT_FLASH_FAILURE;
}

Sint32 syBtFlRead(Sint32 address, void *buffer, Sint32 size)
{
    (void)address;
    (void)buffer;
    (void)size;
    return BOOT_FLASH_FAILURE;
}

Sint32 syBtFlWrite(Sint32 address, void *buffer, Sint32 size)
{
    (void)address;
    (void)buffer;
    (void)size;
    return BOOT_FLASH_FAILURE;
}

Sint32 syBtFlDeleteSct(Sint32 address)
{
    (void)address;
    return BOOT_FLASH_FAILURE;
}

/* the VMU's 48 x 32 screen: no VMU in the Zeebo's input, so the packed image goes nowhere */
void pdVmsLcdBltAsm(void *dst, const void *src)
{
    (void)dst;
    (void)src;
}

void pdVmsLcdBltAsmFlipH(void *dst, const void *src)
{
    (void)dst;
    (void)src;
}

void pdVmsLcdBltAsmFlipV(void *dst, const void *src)
{
    (void)dst;
    (void)src;
}

void pdVmsLcdBltAsmFlipHV(void *dst, const void *src)
{
    (void)dst;
    (void)src;
}

/* the maple driver (mpdrv*.c, kdapi*.c) takes a test-and-set byte before it talks to the bus; it points at a byte of
 * its own, as the SH-4's address of a hardware semaphore would */
static char maple_semaphore;
char *_mp_SemaphoreAddress = &maple_semaphore;

/* Sofdec's MPEG audio synthesis filter, used only by the movie player's audio (mpeg_audio.c): no cutscenes yet, so
 * creating a filter fails, which mpeg_audio.c already answers with a null decoder */
MPEG_SYNTH *mpeg_synth_create(void)
{
    return NULL;
}

void mpeg_synth_destroy(MPEG_SYNTH *filter)
{
    (void)filter;
}

void mpeg_synth_finish(void)
{
}

void mpeg_synth_init(void)
{
}

void mpeg_synth_pcm(MPEG_SYNTH *filter, const Float *samples, Sint32 channel, Sint16 *pcm)
{
    (void)filter;
    (void)samples;
    (void)channel;
    (void)pcm;
}

/* sdk/shinobi/sg_sybt.c: the program's exit and the boot ROM's disc check, both calls into the DC's boot ROM. Here the
 * exit hands control back to the applet for good, and a disc is always there */
extern void zeebo_game_yield(void) __attribute__((weak));
const char *const sygBtBuild = "\nsyBt Ver 1.07 Build:Jun 22 2000 16:16:08\n";

void syBtExit(void)
{
    for (;;) {
        if (zeebo_game_yield) {
            zeebo_game_yield();
        }
    }
}

Sint32 syBtCheckDisc(void)
{
    return 0;
}
