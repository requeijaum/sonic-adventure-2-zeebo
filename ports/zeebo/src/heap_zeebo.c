/* The DC's 16 MB of main RAM (ZA() in zeebo_prelude.h), the module's last .bss: ports/zeebo/elf2mod_sa2.x puts section .zram
 * after the rest, so every address of the module lies below it. The heap sbInitSystem hands to syMallocInit is the DC's last
 * 4 MB of that RAM (CAMLIN_AREA_END .. 0x8d000000), as on the DC. %nobits: the object file does not carry the zeros. */
unsigned char zeebo_ram[0x1000000] __attribute__((aligned(32), section(".zram,\"aw\",%nobits@")));
