/* The overlay programs of the game (a stage, a menu, the title, a Chao area...): the Dreamcast reads each from a disc file into
 * one fixed place. Here each is an image of ARM code and data, linked for a region of the module (tools/zeebo/gen_ovl.py), kept
 * in a file (build/zeebo/ovl/<name>.ovl) and loaded into the region when the game asks for the disc file. The list is
 * generated (programs_zeebo.c, tools/zeebo/link_programs.py). */
#ifndef PROGRAMS_ZEEBO_H
#define PROGRAMS_ZEEBO_H

struct zeebo_program {
    const char *file; /* the disc file the loader names: "STG03.PRS" */
    const char *ovl;  /* the image's file, without the extension: "stg03" */
    int area;         /* 1 for a Chao area (it runs beside CHAO.PRS, in the second region) */
};

extern const struct zeebo_program zeebo_programs[]; /* ends with a NULL file */

/* the program a loader name asks for, or NULL */
const struct zeebo_program *zeebo_program_find(const char *name);
/* load its image into its region and relocate it: the address of its head (the overlay head struct), or NULL */
const void *zeebo_program_load(const struct zeebo_program *zp);

#endif
