#ifndef BUILDMENU_H
#define BUILDMENU_H
#include "menus.h"
#include <stdint.h>

int buildmenu_open(void);
int buildmenu_hit(enum menu_screen screen, int x, int y, struct menu_target *target);
/* Return the next block for a pointer choice, or zero to use the pad. */
uint32_t buildmenu_input(enum menu_screen screen);
#endif
