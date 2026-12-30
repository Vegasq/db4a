/* Construction and Starport share a layout, but use different grid
 * lengths and empty slots. The live catalog is the source of truth. */
#include "buildmenu.h"
#include "unit_internal.h"

enum { BUILD = 0xffbf8e, PORT = 0xffbfcc, EVENT = 0xffbf2b };

int buildmenu_open(void) {
    return menus_screen() == MENU_BUILD || menus_screen() == MENU_PORT;
}

int buildmenu_hit(enum menu_screen screen, int x, int y, struct menu_target *target) {
    bool port = screen == MENU_PORT;
    if (x < 32 || x >= 128 || y < 48 || y >= 48 + (port ? 4 : 6) * 24) return 0;
    int col = (x - 32) / 32, row = (y - 48) / 24, index = 3 * row + col;
    unsigned item = m68k_read8((port ? PORT : BUILD) + index);
    if (item == (port ? 0xff : 0x80)) return 0;
    *target = (struct menu_target){32 + col*32, 48 + row*24, 32, 24, index, 'A'};
    /* Disabled FIX and STOP can still show damage and progress. */
    if (port ? (item == 31 || item == 32) : (item == 0xfc || item == 0xfb))
        target->key = 0;
    return 1;
}

uint32_t buildmenu_input(enum menu_screen screen) {
    struct menu_target t;
    if (!menus_take(screen, m68k_read8(EVENT), &t)) return 0;
    bool port = screen == MENU_PORT;
    uint32_t grid = port ? PORT : BUILD;
    int col = t.index % 3, row = t.index / 3;
    if (t.key) m68k_write8(EVENT, t.key);
    if (m68k_read16(grid - 4) == col && m68k_read16(grid - 2) == row) return 0;

    /* Enter the same offer lookup, preview, price and cursor update as
     * a pad move. The pointer skips only the slide. A click continues
     * directly into the existing purchase/command validation. */
    CPU.d[0] = col;
    CPU.d[1] = row;
    CPU.a[1] = 8; /* distinct from the four directional offsets 0,2,4,6 */
    if (port) return call(28, 0x91d2, t.key ? 0x28ad6 : 0x28c7c);
    return call(28, 0x84c8, t.key ? 0x28894 : 0x288ea);
}
