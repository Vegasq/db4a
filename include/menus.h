#ifndef MENUS_H
#define MENUS_H

/* Native menu input. All rectangles and events use the original 320x224
 * composition. The SDL viewport and recorded input share this space. */
enum menu_screen {
    MENU_NONE, MENU_TITLE, MENU_HOUSE, MENU_MENTAT, MENU_OPTIONS,
    MENU_MISSION, MENU_CONFIRM, MENU_PASSWORD, MENU_BUILD, MENU_PORT
};
enum menu_action { MENU_HOVER, MENU_CLICK, MENU_BACK, MENU_PREV, MENU_NEXT };
/* Frontend-only targets, never sent to the game. */
enum { MENU_DISPLAY = 256, MENU_SAVE, MENU_LOAD, MENU_SKIRMISH, MENU_EXIT, MENU_PAUSE };
struct menu_target {
    int x, y, w, h, index;
    int key; /* native action, or zero for hover */
};

void menus_enable(int on);
int menus_enabled(void);
int menus_ready(void);
void menus_open(enum menu_screen screen);
void menus_close(void);
enum menu_screen menus_screen(void);
int menus_steer(int x, int y);
int menus_hit(int x, int y, struct menu_target *target);
void menus_queue(int action, int x, int y);
void menus_cancel(void);

/* Run at the menu's own input poll. A pointer click and its choice are
 * consumed together, even if the pointer moved between polls. */
int menus_take(enum menu_screen screen, int key, struct menu_target *target);
unsigned menus_input(enum menu_screen screen, unsigned key);

#endif
