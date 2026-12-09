/* The heap sbInitSystem hands to syMallocInit: the Dreamcast's last 4 MB of main memory, here a block of the module's
 * .bss (the SA1 port's arena is .bss too; BREW maps it with the module). Aligned to 32, as syMallocInit's blocks are. */
#include <sg_xpt.h>

#define HEAP_SIZE 0x400000

Uint8 zeebo_heap[HEAP_SIZE] __attribute__((aligned(32)));

/* the DC's 16 MB of main RAM, where the game's fixed areas live (ZA() in zeebo_prelude.h) */
unsigned char zeebo_ram[0x1000000] __attribute__((aligned(32)));
