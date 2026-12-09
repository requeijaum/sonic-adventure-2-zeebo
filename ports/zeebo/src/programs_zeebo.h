/* The programs the resident carries (generated list: programs_zeebo.c, tools/zeebo/link_programs.py). */
#ifndef PROGRAMS_ZEEBO_H
#define PROGRAMS_ZEEBO_H

struct zeebo_program {
    const char *file;            /* the disc file the Dreamcast loads it from, as the game names it: "STG03.PRS" */
    const void *head;            /* its overlay head: name, init, exit, step */
    char *data_start, *data_end; /* its initialised data, as linked */
    char *bss_start, *bss_end;
};

extern const struct zeebo_program zeebo_programs[]; /* ends with a NULL file */

#endif
