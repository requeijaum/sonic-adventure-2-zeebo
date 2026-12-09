/* Zeebo bodies for sdk/shinobi/kcfg.src (SH-4): the Dreamcast boot ROM's configuration services. kbCfgGetId
 * returns the boot ROM's record of the console; the tree reads from it (sdk/shinobi/sg_sycf.c, sg_syBrd.c,
 * sybtcfg.c) the individual ID with two check bytes, the country, the default language and the broadcast
 * standard, each of the last three an ASCII digit, and the settings at byte 16. The Zeebo has none of it, so
 * the record here is fixed: USA ('1'), English ('1'), NTSC ('0'), an ID of 6 bytes that is a placeholder
 * until the port reads the Zeebo's own. */
#include <sg_xpt.h>
#include <shinobi.h>

#define RECORD_BYTES 32
#define ID_CHECK_NOT 0
#define ID_CHECK_SUM 1
#define ID_INDIVIDUAL 2
#define ID_COUNTRY 10
#define ID_LANGUAGE 11
#define ID_BROADCAST 12

static Sint8 config_record[RECORD_BYTES];
static Bool config_ready;

Sint32 kbCfgIni(Sint32 permit)
{
    int i;
    Uint8 sum = 0;

    (void)permit;
    if (!config_ready) {
        for (i = 0; i < SYD_CFG_IID_SIZE; i++) {
            config_record[ID_INDIVIDUAL + i] = (Sint8)(0x5A + i);
            sum = (Uint8)(sum + (Uint8)config_record[ID_INDIVIDUAL + i]);
        }
        config_record[ID_CHECK_SUM] = (Sint8)sum;
        config_record[ID_CHECK_NOT] = (Sint8)(Uint8)~sum;
        config_record[ID_COUNTRY] = '1';
        config_record[ID_LANGUAGE] = '1';
        config_record[ID_BROADCAST] = '0';
        config_ready = TRUE;
    }
    return 0;
}

Sint8 *kbCfgGetId(void)
{
    kbCfgIni(KBD_CFGINI);
    return config_record;
}
