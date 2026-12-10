/* the libc names pl_mpeg.h takes, for the BREW-side build (-nostdinc): the bodies are zmovie_plat.c's own */
#ifndef ZPLM_STRING_H
#define ZPLM_STRING_H
typedef unsigned int size_t;
void *zplm_memmove(void *d, const void *s, size_t n);
void *zplm_memset(void *d, int c, size_t n);
#define memmove zplm_memmove
#define memcpy zplm_memmove
#define memset zplm_memset
#endif
