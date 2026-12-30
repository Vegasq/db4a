/* One human and one computer. Changing the player's faction swaps the
 * opponent if necessary, so every combination on screen is playable. */
#include "menu_mouse.h"
#include "menu_art.h"
#include "settings.h"
#include "skirmish.h"
#include "m68k.h"
#include "inputlog.h"
#include <stdio.h>
#include <stdlib.h>

enum { MAP, PLAYER, ENEMY, ROWS };
enum { NONE, PREVIOUS, NEXT, BACK, PLAY, BROWSE, PICK_MAP };
enum { COLS = 3, PAGE = COLS * 3 };
enum { LEFT = 100, RIGHT = 224, TOP = 44, STEP = 24, MAP_X = 244, MAP_Y = 36 };

typedef struct {
    int row, hover, map, player, enemy, browsing, focus;
} Setup;

static uint32_t pixels[224][320];
static void pixel(int x, int y, unsigned color) { pixels[y][x] = color; }

static unsigned color(int house) {
    static const unsigned colors[] = {0xee4422, 0x4488ee, 0x44ee44};
    return colors[house];
}

static void marker(int x, int y, int house) {
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++)
            pixel(x + i, y + j, abs(i) == 2 || abs(j) == 2 ? MENU_BLACK : color(house));
}

static void preview(const Setup *s, int map, int left, int top, int size, unsigned rim) {
    static const unsigned terrain[16] = {
        0xddaa55, 0x997744, 0x885533, 0xaa7744, 0xffcc66,
        0x665544, 0x442211, 0x775522, 0xdd7722, 0xaa4400
    };
    uint32_t base = skirmish_terrain(map);
    int side = base >> 31 ? 32 : 64;
    for (int y = -2; y < size + 2; y++)
        for (int x = -2; x < size + 2; x++) {
            unsigned rgb = rim;
            if (x >= 0 && y >= 0 && x < size && y < size) {
                int tile = m68k_read8(base + (y * side / size) * side + x * side / size);
                rgb = terrain[m68k_read8(0x5818 + tile) & 15];
            }
            pixel(left + x, top + y, rgb);
        }
    for (int i = 0; i < 2; i++) {
        int tile = skirmish_yard(map, i);
        marker(left + (tile % 64 + 1) * size / side, top + (tile / 64 + 1) * size / side,
               i ? s->enemy : s->player);
    }
}

static void gallery(const Setup *s) {
    int page = s->focus / PAGE;
    char title[32];
    snprintf(title, sizeof title, "SELECT MAP   %d / %d", page + 1, SKIRMISH_MAPS / PAGE);
    menu_center(pixel, 160, 10, title, MENU_WHITE);
    for (int i = 0; i < PAGE; i++) {
        int x = 56 + 104 * (i % COLS), y = 28 + 52 * (i / COLS);
        int map = page * PAGE + i, focus = s->focus == map;
        preview(s, map, x - 16, y, 32, focus ? MENU_CYAN : MENU_BLACK);
        if (focus) menu_arrow(pixel, x - 38, y + 8);
        menu_center(pixel, x, y + 37, skirmish_map_name(map), focus ? MENU_CYAN : MENU_WHITE);
    }
    menu_center(pixel, 56, 192, "< PREV", s->hover == PREVIOUS ? MENU_CYAN : MENU_WHITE);
    menu_center(pixel, 160, 192, "BACK", s->hover == BACK ? MENU_CYAN : MENU_WHITE);
    menu_center(pixel, 264, 192, "NEXT >", s->hover == NEXT ? MENU_CYAN : MENU_WHITE);
}

static void paint(const Setup *s) {
    menu_background(pixels);
    if (s->browsing) {
        gallery(s);
        return;
    }
    menu_center(pixel, 160, 12, "SKIRMISH", MENU_WHITE);
    const char *labels[] = {"MAP", "PLAYER", "ENEMY"};
    const char *values[] = {skirmish_map_name(s->map), house_names[s->player], house_names[s->enemy]};
    for (int i = 0; i < ROWS; i++) {
        int y = TOP + i * STEP, selected = i == s->row;
        if (selected) menu_arrow(pixel, 6, y - 4);
        menu_text(pixel, 26, y, labels[i], MENU_WHITE);
        if (i != MAP) marker(84, y + 3, i == PLAYER ? s->player : s->enemy);
        menu_center(pixel, LEFT, y, "<", selected && s->hover == PREVIOUS ? MENU_CYAN : MENU_WHITE);
        menu_center(pixel, (LEFT + RIGHT) / 2, y, values[i], MENU_CYAN);
        menu_center(pixel, RIGHT, y, ">", selected && s->hover == NEXT ? MENU_CYAN : MENU_WHITE);
    }
    preview(s, s->map, MAP_X, MAP_Y, 64, s->hover == BROWSE ? MENU_CYAN : MENU_BLACK);
    menu_center(pixel, MAP_X + 32, 108, "BROWSE", s->hover == BROWSE ? MENU_CYAN : MENU_WHITE);
    char info[32];
    int side = skirmish_terrain(s->map) >> 31 ? 32 : 64;
    snprintf(info, sizeof info, "%02d / %d   %dX%d", s->map + 1, SKIRMISH_MAPS, side, side);
    menu_center(pixel, 162, 28, info, MENU_WHITE);
    menu_center(pixel, 122, 114, "DESTROY THE ENEMY BASE", MENU_WHITE);
    menu_center(pixel, 60, 192, "< BACK", s->hover == BACK ? MENU_CYAN : MENU_WHITE);
    menu_center(pixel, 240, 192, "START BATTLE >", s->hover == PLAY ? MENU_CYAN : MENU_WHITE);
}

static int hit(Setup *s, int x, int y) {
    if ((unsigned)x >= 320 || (unsigned)y >= 224) return NONE;
    if (s->browsing) {
        if (y >= 184 && y < 208) return x < 108 ? PREVIOUS : x < 212 ? BACK : NEXT;
        if (x < 4 || x >= 316 || y < 24 || y >= 180) return NONE;
        s->focus = (s->focus / PAGE) * PAGE + (y - 24) / 52 * COLS + (x - 4) / 104;
        return PICK_MAP + s->focus;
    }
    if (x >= 240 && x < 312 && y >= 32 && y < 122) {
        s->row = MAP;
        return BROWSE;
    }
    if (y >= 184 && y < 208) {
        if (x >= 12 && x < 108) return BACK;
        if (x >= 168 && x < 312) return PLAY;
    }
    if (x < 6 || x >= 238) return NONE;
    for (int i = 0; i < ROWS; i++) {
        if (abs(y - (TOP + i * STEP + 4)) >= STEP / 2) continue;
        s->row = i;
        return x < LEFT - 10 ? NONE : x < LEFT + 10 ? PREVIOUS : NEXT;
    }
    return NONE;
}

static void change(Setup *s, int direction) {
    if (s->row == MAP) s->map = (s->map + direction + SKIRMISH_MAPS) % SKIRMISH_MAPS;
    if (s->row == PLAYER) {
        int old = s->player;
        s->player = (old + direction + SKIRMISH_HOUSES) % SKIRMISH_HOUSES;
        if (s->player == s->enemy) s->enemy = old;
    }
    if (s->row == ENEMY) {
        do s->enemy = (s->enemy + direction + SKIRMISH_HOUSES) % SKIRMISH_HOUSES;
        while (s->enemy == s->player);
    }
}

int skirmish_dialog(SDL_Renderer *ren, unsigned frame) {
    Setup s = {.player = 1, .enemy = 0};
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888,
                                         SDL_TEXTUREACCESS_STREAMING, 320, 224);
    if (!tex) { fprintf(stderr, "skirmish: %s\n", SDL_GetError()); return 1; }
    int cursor = SDL_ShowCursor(SDL_QUERY);
    SDL_ShowCursor(SDL_ENABLE);
    int running = 1, pressed = NONE, row = -1, redraw = 1;
    while (running) {
        if (redraw) {
            if (display_menu_viewport(ren)) break;
            paint(&s);
            SDL_UpdateTexture(tex, NULL, pixels, sizeof pixels[0]);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, tex, NULL, NULL);
            SDL_RenderPresent(ren);
        }
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) break;
        int action = NONE, old_row = s.row, old_hover = s.hover;
        if (e.type == SDL_QUIT) running = 0;
        if (e.type == SDL_KEYDOWN && !e.key.repeat && s.browsing) {
            s.hover = NONE;
            int delta = 0;
            switch (e.key.keysym.sym) {
            case SDLK_ESCAPE: action = BACK; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: action = PICK_MAP + s.focus; break;
            case SDLK_LEFT: delta = -1; break;
            case SDLK_RIGHT: delta = 1; break;
            case SDLK_UP: delta = -COLS; break;
            case SDLK_DOWN: delta = COLS; break;
            case SDLK_PAGEUP: action = PREVIOUS; break;
            case SDLK_PAGEDOWN: action = NEXT; break;
            }
            s.focus = (s.focus + delta + SKIRMISH_MAPS) % SKIRMISH_MAPS;
        } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            s.hover = NONE;
            switch (e.key.keysym.sym) {
            case SDLK_ESCAPE: action = BACK; break;
            case SDLK_SPACE: action = BROWSE; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: action = PLAY; break;
            case SDLK_TAB: case SDLK_DOWN: s.row = (s.row + 1) % ROWS; break;
            case SDLK_UP: s.row = (s.row + ROWS - 1) % ROWS; break;
            case SDLK_LEFT: action = PREVIOUS; break;
            case SDLK_RIGHT: action = NEXT; break;
            }
        }
        if (e.type == SDL_MOUSEMOTION) s.hover = hit(&s, e.motion.x, e.motion.y);
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            if (e.button.button == SDL_BUTTON_RIGHT) action = BACK;
            if (e.button.button == SDL_BUTTON_LEFT) {
                pressed = hit(&s, e.button.x, e.button.y);
                row = s.row;
            }
        }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            int released = hit(&s, e.button.x, e.button.y);
            if (released == pressed && row == s.row) action = released;
            pressed = NONE;
        }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            pressed = s.hover = NONE;
        if (e.type == SDL_MOUSEWHEEL) {
            double steps = wheel_steps(&e.wheel);
            if (steps) action = steps < 0 ? NEXT : PREVIOUS;
        }
        if (s.browsing) {
            if (action == NEXT || action == PREVIOUS) {
                int step = action == NEXT ? PAGE : -PAGE;
                s.focus = (s.focus + step + SKIRMISH_MAPS) % SKIRMISH_MAPS;
                pressed = NONE;
            } else if (action == BACK || action >= PICK_MAP) {
                if (action >= PICK_MAP) s.map = action - PICK_MAP;
                s.browsing = s.hover = pressed = 0;
            }
        } else if (action == BROWSE) {
            s.browsing = 1;
            s.focus = s.map;
            s.hover = pressed = NONE;
        } else if (action == BACK) break;
        else if (action == PLAY && skirmish_start(s.map, s.player, s.enemy)) {
            inputlog_record_skirmish(frame);
            break;
        } else if (action == NEXT || action == PREVIOUS) change(&s, action == NEXT ? 1 : -1);
        menu_mouse_cursor(s.hover != NONE);
        redraw = action || old_row != s.row || old_hover != s.hover ||
                 e.type == SDL_WINDOWEVENT || e.type == SDL_KEYDOWN;
    }
    menu_mouse_cursor(0);
    SDL_ShowCursor(cursor);
    SDL_DestroyTexture(tex);
    return running;
}
