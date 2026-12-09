/* The DC's 16 MB of main RAM (ZA() in zeebo_prelude.h). The applet allocates it (sa2g_start) before the game runs. The
 * heap sbInitSystem hands to syMallocInit is the DC's last 4 MB of that RAM (CAMLIN_AREA_END .. 0x8d000000), as on the DC. */
unsigned char *zeebo_ram;
