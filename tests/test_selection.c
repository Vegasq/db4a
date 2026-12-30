/* Exercise the HUD's window-to-map transform and stable portrait IDs.
 * Build a two-page selection without needing a full mission replay. */
#include "battle.h"
#include "menu_mouse.h"
#include "menus.h"
#include "mouse.h"
#include "m68k.h"
#include "render.h"
#include "settings.h"
#include "system.h"
#include "unit_fields.h"
#include <assert.h>

static void click(SDL_Renderer *ren, int wx, int wy) {
    float x, y;
    SDL_RenderWindowToLogical(ren, wx, wy, &x, &y);
    SDL_Event e = {0};
    int dialog = 0;
    e.button.x = (int)x;
    e.button.y = (int)y;
    e.button.button = SDL_BUTTON_LEFT;
    e.type = SDL_MOUSEBUTTONDOWN;
    assert(menu_mouse_event(ren, &e, 0, &dialog));
    e.type = SDL_MOUSEBUTTONUP;
    assert(menu_mouse_event(ren, &e, 0, &dialog));
    assert(!dialog);
}

int main(void) {
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Window *win = SDL_CreateWindow("selection", 0, 0, 1200, 672, 0);
    assert(win);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    assert(ren && !display_init_hud(ren));
    system_reset();
    mouse_enable(1);
    menus_enable(1);
    m68k_write32(0xffe002, 0x6d0c);
    m68k_write16(0xffc264, 3);
    m68k_write16(PLAYER_HOUSE, 0);
    struct battle_state state = {.count = 14};
    for (int i = 0; i < state.count; i++) {
        unsigned id = state.ids[i] = 30 + i;
        uint32_t u = m68k_read32(UNIT_TABLE + 4 * id);
        m68k_write16(u + OBJECT_ID, id);
        m68k_write8(u + OBJECT_TYPE, 13);
        m68k_write16(u + OBJECT_FLAGS, 3);
        m68k_write8(u + VISIBILITY, 1);
        m68k_write16(u + HIT_POINTS, 40);
        m68k_write16(u + UNIT_SPRITE, 1);
    }
    render_hud->visible = 1;
    for (int zoom = 1; zoom <= 3; zoom++) {
        assert(battle_load(&state));
        assert(!SDL_RenderSetLogicalSize(ren, 400 * zoom, 224 * zoom));
        menu_mouse_paint();
        SDL_Rect panel = display_roster(1200, 672);
        assert(panel.w == 448 && panel.h == 166);
        click(ren, panel.x + panel.w - 16, panel.y + 14);
        menu_mouse_paint();
        int x = panel.x + 40, y = panel.y + 56;
        assert(menu_mouse_hover(ren, x, y, 0, 0));
        menu_mouse_paint();
        assert(render_hud->roster_hover == 43);
        click(ren, x, y);
        uint8_t button = 0;
        uint16_t tile = 0;
        battle_command(&tile, &button);
        struct battle_member selected[BATTLE_UNITS];
        assert(!button && battle_members(selected) == 1 && selected[0].id == 42);
        menu_mouse_paint();
    }
    assert(!menu_escape(1));
    uint8_t button = 0;
    uint16_t tile = 0;
    battle_command(&tile, &button);
    assert(button == 'S');
    menu_mouse_close();
    display_close_hud();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    puts("Selection panel paging and portrait clicks passed at three zoom levels.");
}
