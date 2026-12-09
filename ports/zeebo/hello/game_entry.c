/* the game's entry for the applet that carries the resident program: a reference to the game's main, which nothing in C
 * calls (the startup code of the DC held its address). the applet runs it in a fiber: ports/zeebo/hello/hello.c */
extern void main(void);
void (*volatile sa2g_entry)(void) = main;
