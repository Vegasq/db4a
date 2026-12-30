/* Exercise the SDL browser and real machine serializer in a disposable folder. */
#include "save_menu.h"
#include "savestate.h"
#include "skirmish.h"
#include "menu_mouse.h"
#include "settings.h"
#include "menus.h"
#include "m68k.h"
#include "system.h"
#include <assert.h>
#include <string.h>

static void key(SDL_Keycode k) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    e.key.state = SDL_PRESSED;
    assert(SDL_PushEvent(&e) == 1);
    e.type = SDL_KEYUP;
    e.key.state = SDL_RELEASED;
    assert(SDL_PushEvent(&e) == 1);
}

static void click(int x, int y) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_MOUSEBUTTONDOWN;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = x;
    e.button.y = y;
    assert(SDL_PushEvent(&e) == 1);
    e.type = SDL_MOUSEBUTTONUP;
    assert(SDL_PushEvent(&e) == 1);
}

static void target(enum menu_screen screen, int x, int y, int key) {
    struct menu_target t;
    menus_open(screen);
    assert(menus_hit(x, y, &t) && t.key == key);
    menus_queue(MENU_CLICK, x, y);
    assert(!menus_input(screen, 0));
}

static void check_state(const char *path, unsigned expected) {
    uint32_t pc, frame;
    assert(!savestate_read(path, &pc, &frame));
    assert(frame == expected && CPU.d[3] == expected);
}

int main(void) {
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Window *win = SDL_CreateWindow("saves", 0, 0, 800, 450, 0);
    assert(win);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    assert(ren);
    uint32_t pc = system_reset();
    unsigned frame = 0;
    menus_enable(1);
    assert(menu_escape(frame) == MENU_PAUSE);
    key(SDLK_ESCAPE);
    assert(pause_dialog(ren));
    key(SDLK_DOWN);
    key(SDLK_RETURN);
    assert(!pause_dialog(ren));
    click(160, 100);
    assert(!pause_dialog(ren));
    menus_open(MENU_TITLE);
    assert(!menu_escape(frame));
    assert(menus_input(MENU_TITLE, 0) == 'A' && m68k_read16(0xffd70e) == 168);
    for (int screen = MENU_OPTIONS; screen <= MENU_MISSION; screen++) {
        menus_open(screen);
        assert(!menu_escape(frame));
        assert(menus_input(screen, 0) == 'S');
        target(screen, 240, 172, MENU_EXIT);
        SDL_Event e = {0};
        int dialog = 0;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = 240;
        e.button.y = 172;
        e.type = SDL_MOUSEBUTTONDOWN;
        assert(menu_mouse_event(ren, &e, frame, &dialog) && !dialog);
        e.button.y = 156;
        e.type = SDL_MOUSEBUTTONUP;
        assert(menu_mouse_event(ren, &e, frame, &dialog) && !dialog);
        e.button.y = 172;
        e.type = SDL_MOUSEBUTTONDOWN;
        assert(menu_mouse_event(ren, &e, frame, &dialog) && !dialog);
        e.type = SDL_MOUSEBUTTONUP;
        assert(menu_mouse_event(ren, &e, frame, &dialog) && dialog == MENU_EXIT);
    }
    target(MENU_TITLE, 160, 188, MENU_LOAD);
    key(SDLK_ESCAPE);
    assert(save_dialog(ren, 0, 0, 0, &pc, &frame) == SAVE_BACK);

    target(MENU_MISSION, 240, 140, MENU_SAVE);
    target(MENU_MISSION, 240, 156, MENU_LOAD);
    m68k_write16(0xffc274, 1);
    for (unsigned i = 1; i <= 5; i++) {
        frame = CPU.d[3] = i;
        click(48, 40);
        click(240, 196);
        assert(save_dialog(ren, 1, 1, 0, &pc, &frame) == SAVE_BACK);
    }
    const char *first = "games/game-000001.db4a";
    check_state(first, 1);
    FILE *f = fopen(first, "rb");
    char label[24];
    assert(f && !fseek(f, -24, SEEK_END) && fread(label, 1, 24, f) == 24);
    assert(!memcmp(label, "D4SGGAME 001", 12));
    fclose(f);

    /* Files are newest first, with a stable order on same-second writes. */
    menus_open(MENU_TITLE);
    click(292, 196);
    click(48, 40);
    CPU.d[3] = 0;
    assert(save_dialog(ren, 0, 0, 0, &pc, &frame) == SAVE_RESUME_MISSION);
    assert(frame == 1 && CPU.d[3] == 1);

    const char *last = "games/game-000005.db4a";
    menus_open(MENU_MISSION);
    key(SDLK_DOWN);
    key(SDLK_RETURN);
    key(SDLK_ESCAPE);
    key(SDLK_ESCAPE);
    assert(save_dialog(ren, 1, 1, 0, &pc, &frame) == SAVE_BACK);
    check_state(last, 5);

    /* A failed replacement leaves the previous save usable. */
    f = fopen("games/game-000005.db4a.tmp", "wb");
    assert(f);
    fclose(f);
    key(SDLK_DOWN);
    key(SDLK_RETURN);
    key(SDLK_RETURN);
    key(SDLK_ESCAPE);
    key(SDLK_ESCAPE);
    assert(save_dialog(ren, 1, 1, 0, &pc, &frame) == SAVE_BACK);
    check_state(last, 5);
    assert(!remove("games/game-000005.db4a.tmp"));
    frame = CPU.d[3] = 6;
    key(SDLK_DOWN);
    key(SDLK_RETURN);
    key(SDLK_RETURN);
    assert(save_dialog(ren, 1, 1, 0, &pc, &frame) == SAVE_BACK);
    check_state(last, 6);
    check_state(first, 1);

    /* Truncate after the CPU and RAM records. No part may be committed. */
    f = fopen(first, "rb");
    FILE *bad = fopen("broken.state", "wb");
    assert(f && bad);
    for (int i = 0; i < 70000; i++) fputc(fgetc(f), bad);
    fclose(f);
    fclose(bad);
    CPU.d[3] = frame = 77;
    m68k_write16(0xffc274, 2);
    assert(savestate_read("broken.state", &pc, &frame) == -3);
    assert(frame == 77 && CPU.d[3] == 77 && m68k_read16(0xffc274) == 2);

    /* Keep a configured quicksave accessible even with no manual slots. */
    assert(!savestate_write(quick_path(), pc, frame));
    SDL_setenv("DB4A_SAVES", "empty", 1);
    frame = CPU.d[3] = 0;
    key(SDLK_RETURN);
    key(SDLK_ESCAPE);
    key(SDLK_ESCAPE);
    assert(save_dialog(ren, 0, 1, 0, &pc, &frame) == SAVE_BACK);
    assert(!frame && !CPU.d[3]);
    menus_open(MENU_TITLE);
    key(SDLK_RETURN);
    assert(save_dialog(ren, 0, 0, 0, &pc, &frame) == SAVE_LOADED);
    assert(frame == 77 && CPU.d[3] == 77);
    /* A named skirmish must survive a trip through a campaign state. */
    target(MENU_TITLE, 160, 196, MENU_SKIRMISH);
    assert(!skirmish_start(4, 2, 2));
    assert(!skirmish_start(SKIRMISH_MAPS, 2, 1));
    /* Preview a small grid, cancel a page change, then pick the last
       map with the mouse and set Ordos vs Atreides with the keyboard. */
    click(276, 64);
    click(56, 148);
    key(SDLK_SPACE);
    key(SDLK_PAGEDOWN);
    key(SDLK_ESCAPE);
    click(276, 110);
    click(56, 196);
    click(264, 148);
    key(SDLK_DOWN);
    key(SDLK_RIGHT);
    key(SDLK_DOWN);
    key(SDLK_RIGHT);
    key(SDLK_RETURN);
    assert(skirmish_dialog(ren, frame));
    assert(skirmish.active && skirmish.map == 26 && skirmish.player == 2 && skirmish.enemy == 1);
    menus_open(MENU_MISSION);
    key(SDLK_RETURN);
    key(SDLK_RETURN);
    assert(save_dialog(ren, 1, 1, 0, &pc, &frame) == SAVE_BACK);
    check_state(quick_path(), 77);
    assert(!skirmish.active);
    SDL_setenv("DB4A_STATE", "missing.db4a", 1);
    menus_open(MENU_TITLE);
    key(SDLK_RETURN);
    assert(save_dialog(ren, 0, 0, 0, &pc, &frame) == SAVE_RESUME_MISSION);
    assert(skirmish.active && skirmish.map == 26 && skirmish.player == 2 && skirmish.enemy == 1);
    menu_mouse_close();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    puts("Save browser passed creation, paging, overwrite, cancel, failed load, quicksave and skirmish.");
    return 0;
}
