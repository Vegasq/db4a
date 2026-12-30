/* Direct pointer targets for each native input loop. No synthetic pad
 * presses. Never infer the current screen from a previous screen's RAM. */
#include "menus.h"
#include "buildmenu.h"
#include "config.h"
#include "m68k.h"
#include "native.h"
#include <stdlib.h>
#include <stdio.h>

enum { X = 0xffdbf0, Y = X + 2, DY = X + 8, DX = X + 10, ROW = X + 12,
       ANSWER = 0xffa62c, HOUSE = 0xffbef8, SLIDE = 0xffbf02, TITLE = 0xffd70e,
       QUEUE = 16 };
static int enabled, ready;
static enum menu_screen active;
static int px = -1, py = -1, moved;
static struct menu_target pending[QUEUE];
static unsigned first, count;

enum menu_screen menus_screen(void) { return active; }
int menus_enabled(void) { return enabled; }
int menus_ready(void) { return ready; }

void menus_cancel(void) { first = count = 0; }

/* Claim the menu as its controls appear, before fade-in finishes. Also
 * called at the input poll so a fresh process can load a menu save. */
void menus_open(enum menu_screen screen) {
    if (active == screen || (!enabled && screen != MENU_NONE)) return;
    active = screen;
    ready = 0;
    menus_cancel();
    moved = 1;
    if (getenv("DB4A_LOG_MENUS") || getenv("DB4A_LOG_CONSOLE")) {
        static const char *names[] = {"none", "title", "house", "mentat", "options",
            "mission options", "confirm", "password", "build console", "starport"};
        fprintf(stderr, "[menus] %s\n", names[screen]);
    }
}

void menus_close(void) { menus_open(MENU_NONE); }

void menus_enable(int on) {
    enabled = on && cfg_bool("DB4A_MENU_MOUSE", 1) && native_active() && !native_checking();
    menus_close();
}

int menus_steer(int x, int y) {
    if (x != px || y != py) moved = 1;
    px = x;
    py = y;
    return active != MENU_NONE;
}

static int contains(struct menu_target t, int x, int y) {
    return x >= t.x && x < t.x + t.w && y >= t.y && y < t.y + t.h;
}

int menus_hit(int x, int y, struct menu_target *t) {
    if ((unsigned)x >= 320 || (unsigned)y >= 224) return 0;
    int i;
    switch (active) {
    case MENU_BUILD: case MENU_PORT:
        return buildmenu_hit(active, x, y, t);
    case MENU_TITLE:
        if (y >= 184) {
            int match = y >= 192;
            *t = (struct menu_target){120, match ? 192 : 184, 88, 8, -1,
                                      match ? MENU_SKIRMISH : MENU_LOAD};
            break;
        }
        i = (y - 160) / 8;
        if (i < 0 || i > 2) return 0;
        *t = (struct menu_target){120, 160 + i*8, 88, 8, i, 'A'};
        break;
    case MENU_HOUSE:
        i = (x - 32) / 88;
        if (i < 0 || i > 2) return 0;
        *t = (struct menu_target){32 + i*88, 64, 80, 88, i, 64};
        break;
    case MENU_MENTAT:
        i = y >= 192;
        *t = (struct menu_target){192, 168 + i*24, 80, 16, i, 64};
        break;
    case MENU_CONFIRM:
        i = x >= 160;
        *t = (struct menu_target){108 + i*68, 130, 36, 18, i, 'A'};
        break;
    case MENU_OPTIONS: case MENU_MISSION: case MENU_PASSWORD:
        if (y >= 188) {
            if (active == MENU_PASSWORD)
                *t = (struct menu_target){68, 188, 176, 16, -1, 'S'};
            else if (x < 182)
                *t = (struct menu_target){36, 188, 144, 16, -1, 'S'};
            else
                *t = (struct menu_target){184, 188, 100, 16, -2, MENU_DISPLAY};
            break;
        }
        if (active == MENU_PASSWORD) {
            if (x < 84 || x >= 244 || y < 52 || y >= 100) return 0;
            int col = (x - 84)/16, row = (y - 52)/16;
            int end = row == 2 && col >= 8;
            if (end) col = 8;
            *t = (struct menu_target){84 + 16*col, 52 + 16*row, end ? 32 : 16,
                                       16, row*10 + col, 'A'};
            break;
        }
        if (x >= 184 && y >= 132 && y < 180 && (active == MENU_MISSION || y >= 164)) {
            static const int actions[] = {MENU_SAVE, MENU_LOAD, MENU_EXIT};
            int row = (y - 132) / 16;
            *t = (struct menu_target){184, 132 + row * 16, 112, 16, -1, actions[row]};
            break;
        }
        /* The gap above Enter Password spans one full row. */
        i = (y - 36) / 16;
        if (i < 0 || i == 5 || i > (active == MENU_MISSION ? 8 : 6)) return 0;
        int preview = i == 3 || i == 4;
        *t = (struct menu_target){12, 36 + i*16, preview ? 284 : 208, 16, i - (i > 5), 'A'};
        if (preview && x >= 152 && x < 168) { t->x = 152; t->w = 16; t->key = 'L'; }
        if (preview && x >= 296) { t->x = 296; t->w = 16; t->key = 'R'; }
        break;
    default: return 0;
    }
    return contains(*t, x, y);
}

void menus_queue(int action, int x, int y) {
    struct menu_target t;
    if (!active || count == QUEUE) return;
    if (action == MENU_BACK) {
        switch (active) {
        case MENU_BUILD: case MENU_PORT: x = 48; y = 60; break;
        case MENU_OPTIONS: case MENU_MISSION: case MENU_PASSWORD: x = 160; y = 196; break;
        case MENU_CONFIRM: x = 192; y = 138; break;
        default: return;
        }
    }
    if (!menus_hit(x, y, &t) || !t.key || t.key >= MENU_DISPLAY) return;
    if (action == MENU_PREV || action == MENU_NEXT) {
        if ((active != MENU_OPTIONS && active != MENU_MISSION) ||
            (t.index != 3 && t.index != 4)) return;
        t.key = action == MENU_PREV ? 'L' : 'R';
    } else if (action != MENU_CLICK && action != MENU_BACK) return;
    pending[(first + count++) % QUEUE] = t;
}

int menus_take(enum menu_screen screen, int key, struct menu_target *t) {
    if (!enabled) return 0;
    menus_open(screen);
    ready = 1;
    if (count) {
        *t = pending[first];
        first = (first + 1) % QUEUE;
        count--;
        moved = !contains(*t, px, py);
        return 1;
    }
    /* An idle pointer should never pull the highlight back after a key. */
    if (!moved) return 0;
    moved = 0;
    if (key || !menus_hit(px, py, t)) return 0;
    t->key = 0;
    return 1;
}

unsigned menus_input(enum menu_screen screen, unsigned key) {
    struct menu_target t;
    if (!menus_take(screen, key, &t)) return key;
    if (t.index < 0) return t.key;
    switch (screen) {
    case MENU_TITLE:
        m68k_write16(TITLE, t.y);
        break;
    case MENU_HOUSE:
        m68k_write16(SLIDE, 0);
        m68k_write16(HOUSE, t.x);
        break;
    case MENU_MENTAT:
        for (int i = 0; i < 3; i++) m68k_write16(ANSWER + 8*i, 128 + t.y);
        break;
    case MENU_MISSION: case MENU_OPTIONS:
        m68k_write16(DY, 0);
        m68k_write16(ROW, t.index);
        m68k_write16(Y, t.y);
        break;
    case MENU_CONFIRM:
        m68k_write16(DX, 0);
        m68k_write16(X, 112 + 68*t.index);
        break;
    case MENU_PASSWORD:
        m68k_write16(X, t.x);
        m68k_write16(Y, t.y);
        break;
    default: break;
    }
    return t.key;
}
