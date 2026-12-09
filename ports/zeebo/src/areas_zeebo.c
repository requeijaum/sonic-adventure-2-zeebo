/* The static initializers of the game that held a fixed RAM address are offsets now (ZA_OFF in zeebo_prelude.h): the RAM
 * block does not exist at link time. Once sa2g_start has it, this adds its base to each of them. The module ones (scene, script, garden, pitfall) are weak: the
 * resident does not carry them, the programs do. */
void zeebo_rebase_scene(void) __attribute__((weak));
void zeebo_rebase_script(void) __attribute__((weak));
void zeebo_rebase_camlin(void) __attribute__((weak));
void zeebo_rebase_camset(void) __attribute__((weak));
void zeebo_rebase_mini_event(void) __attribute__((weak));
void zeebo_rebase_fall(void) __attribute__((weak));
void zeebo_rebase_garden(void) __attribute__((weak));
void zeebo_rebase_pitfall(void) __attribute__((weak));

void zeebo_rebase_all(void)
{
    if (zeebo_rebase_scene) {
        zeebo_rebase_scene();
    }
    if (zeebo_rebase_script) {
        zeebo_rebase_script();
    }
    if (zeebo_rebase_camlin) {
        zeebo_rebase_camlin();
    }
    if (zeebo_rebase_camset) {
        zeebo_rebase_camset();
    }
    if (zeebo_rebase_mini_event) {
        zeebo_rebase_mini_event();
    }
    if (zeebo_rebase_fall) {
        zeebo_rebase_fall();
    }
    if (zeebo_rebase_garden) {
        zeebo_rebase_garden();
    }
    if (zeebo_rebase_pitfall) {
        zeebo_rebase_pitfall();
    }
}
