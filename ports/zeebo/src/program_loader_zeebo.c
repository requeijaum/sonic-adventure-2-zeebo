/* The overlay programs at run time (tools/zeebo/gen_ovl.py makes the images): the game's loader asks for a disc file by name, this
 * reads the program's image (<name>.ovl) into its region of the module, shifts its absolute words by how far the module
 * has moved from where it was linked, clears its bss and gives back its head. Loading it afresh gives the program the statics
 * it would have had from the disc. */
#include "programs_zeebo.h"
#include "zeebo_file.h"

extern char zovl_prog[], zovl_area[];
extern void gdFsOpen(void);
extern void zeebo_note(const char *what, unsigned value);
extern void zeebo_game_yield(void);

typedef unsigned long size_t;
void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);

static int same_name(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a, y = *b;

        if (x >= 'a' && x <= 'z') {
            x -= 32;
        }
        if (y >= 'a' && y <= 'z') {
            y -= 32;
        }
        if (x != y) {
            return 0;
        }
        if (x == 0) {
            return 1;
        }
    }
}

/* name as the loader has it: "ADVERTISE.PRS", or with the directory, "SONIC2/ADVERTISE.PRS" */
const struct zeebo_program *zeebo_program_find(const char *name)
{
    const char *base = name;
    const char *p;
    int i;

    for (p = name; *p; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    for (i = 0; zeebo_programs[i].file != 0; i++) {
        if (same_name(zeebo_programs[i].file, base)) {
            return &zeebo_programs[i];
        }
    }
    return 0;
}

struct ovl_head {
    char magic[4];
    unsigned link, ref, image, bss, head, nrel, pad; /* pad: the resident's gdFsOpen when linked */
};

const void *zeebo_program_load(const struct zeebo_program *zp)
{
    char path[64];
    struct ovl_head h;
    unsigned char *region = (unsigned char *)(zp->area ? zovl_area : zovl_prog);
    void *file;
    int size = 0, i, n;
    unsigned delta, delta_ro;

    n = 0;
    for (const char *s = zp->ovl; *s && n < 40; s++) {
        path[n++] = *s;
    }
    path[n++] = '.';
    path[n++] = 'o';
    path[n++] = 'v';
    path[n++] = 'l';
    path[n] = 0;
    file = zeebo_file_open(path, &size);
    if (file == 0) {
        zeebo_note("SA2G program image missing", 0);
        return 0;
    }
    if (zeebo_file_read(file, 0, &h, (int)sizeof h) != (int)sizeof h || h.magic[0] != 'O' || h.magic[1] != 'V' ||
        h.magic[2] != 'L' || h.magic[3] != '3') {
        zeebo_file_close(file);
        zeebo_note("SA2G program image bad", 0);
        return 0;
    }
    /* the image first, then the relocations in chunks (their offsets sit between the header and the image) */
    delta = (unsigned)region - h.link;                     /* the read-write side: regions, data, bss, the RAM block */
    delta_ro = (unsigned)gdFsOpen - h.pad;
    zeebo_note("SA2G ovl delta rw", delta);
    zeebo_note("SA2G ovl delta ro", delta_ro);                 /* the code side: the segments load apart, so the two differ */
    if (zeebo_file_read(file, (int)(sizeof h + h.nrel * 4), region, (int)h.image) != (int)h.image) {
        zeebo_file_close(file);
        zeebo_note("SA2G program image short", 0);
        return 0;
    }
    for (i = 0; i < (int)h.nrel;) {
        static unsigned chunk[1024];
        int count = (int)h.nrel - i < 1024 ? (int)h.nrel - i : 1024;
        int k;

        if (zeebo_file_read(file, (int)(sizeof h + i * 4), chunk, count * 4) != count * 4) {
            zeebo_file_close(file);
            zeebo_note("SA2G program relocations short", 0);
            return 0;
        }
        for (k = 0; k < count; k++) {
            unsigned off = chunk[k] & 0x3FFFFFFFu;
            unsigned *word = (unsigned *)(region + off);

            switch (chunk[k] >> 30) {
            case 0:
                *word += delta;
                break;
            case 1:
                *word += delta_ro;
                break;
            default: /* a call or jump from the region to the code: its distance changed by the segments' difference */
                *word = (*word & 0xFF000000u) | ((*word + ((delta_ro - delta) >> 2)) & 0x00FFFFFFu);
                break;
            }
        }
        i += count;
    }
    zeebo_file_close(file);
    memset(region + h.image, 0, h.bss);
    return region + h.head;
}
