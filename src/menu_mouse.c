/* SDL presentation and gestures for the fixed-size menus and HUD. The
 * game handlers in menus.c own the actual choices, including on replay. */
#include "menu_mouse.h"
#include "menus.h"
#include "settings.h"
#include "battle.h"
#include "battle_mouse.h"
#include "m68k.h"
#include "unit_fields.h"
#include "inputlog.h"
#include "menu_art.h"
#include "skirmish.h"
#include "render.h"

static SDL_Cursor *hand;
static const SDL_Rect button = {256, 125, 48, 14};
static int hot_button, hot, pressing;
static enum menu_screen pressed_screen;
static struct menu_target hover, pressed;

/* The panel uses HUD pixels. Keep the IDs from the last frame so that a
 * moving unit (or a casualty) cannot turn a click into a different pick. */
enum {
    COLS = 6, ROWS = 2, PAGE = COLS * ROWS, SLOT_W = 36, SLOT_H = 32,
    HEADER = 15, PAD = 4,
    HUD_NONE = 0, HUD_MENU = -1, HUD_REPEAT = -2, HUD_PANEL = -3,
    HUD_PREV = -4, HUD_NEXT = -5
};
static struct battle_member roster[BATTLE_UNITS];
static int roster_count, columns, grid_x, page, pressed_hud, press_mod;

static int roster_hit(int wx, int wy, int w, int h) {
    if (!render_hud->roster_w) return HUD_NONE;
    SDL_Rect area = display_roster(w, h);
    SDL_Point p = {wx, wy};
    if (!SDL_PointInRect(&p, &area)) return HUD_NONE;
    int x = (wx - area.x) * render_hud->roster_w / area.w;
    int y = (wy - area.y) * render_hud->roster_h / area.h;
    if (y < HEADER) {
        if (roster_count > PAGE) {
            int right = render_hud->roster_w - x;
            if (right <= 16 && (page + 1) * PAGE < roster_count) return HUD_NEXT;
            if (right > 40 && right <= 56 && page) return HUD_PREV;
        }
        return HUD_PANEL;
    }
    if (x < grid_x || x >= grid_x + columns * SLOT_W || y >= render_hud->roster_h - PAD)
        return HUD_PANEL;
    int n = page * PAGE + (y - HEADER) / SLOT_H * columns + (x - grid_x) / SLOT_W;
    return n < roster_count ? (int)roster[n].id + 1 : HUD_PANEL;
}

static void turn_page(int step) {
    if (page + step >= 0 && (page + step) * PAGE < roster_count) page += step;
}

static void hud_action(unsigned frame, enum battle_action action, int id) {
    struct battle_event event = {.action = action, .x = id};
    battle_queue(event);
    inputlog_record_battle(frame, event);
}

/* HUD and battlefield have independent viewports. This button can even
 * sit in a side bar when the map is square. */
static int over_button(SDL_Renderer *ren, int wx, int wy) {
    if (!menus_enabled() || !render_hud || !render_hud->visible || !battle_active()) return 0;
    int w, h;
    SDL_GetWindowSize(SDL_RenderGetWindow(ren), &w, &h);
    int panel = roster_hit(wx, wy, w, h);
    if (panel) return panel;
    SDL_Rect side = display_sidebar(w, h);
    if (wx < side.x || wy < 0 || side.w <= 0 || side.h <= 0) return 0;
    SDL_Point p = {224 + (wx - side.x) * 96 / side.w, wy * 224 / side.h};
    if (SDL_PointInRect(&p, &button)) return HUD_MENU;
    SDL_Rect pictures = {272, 48, 32, 64};
    if (SDL_PointInRect(&p, &pictures) && battle_producer() >= 0) return HUD_REPEAT;
    return HUD_NONE;
}

void menu_mouse_cursor(int want_hand) {
    if (want_hand && !hand) hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    SDL_Cursor *next = want_hand && hand ? hand : SDL_GetDefaultCursor();
    if (next && SDL_GetCursor() != next) SDL_SetCursor(next);
}

void menu_mouse_cancel(void) {
    hot_button = hot = pressing = pressed_hud = 0;
    menus_cancel();
    menu_mouse_cursor(0);
}

void menu_mouse_close(void) {
    menu_mouse_cancel();
    if (hand) SDL_FreeCursor(hand);
    hand = NULL;
}

int menu_mouse_hover(SDL_Renderer *ren, int wx, int wy, int x, int y) {
    if (!menus_enabled()) return 0;
    hot_button = over_button(ren, wx, wy);
    hot = menus_hit(x, y, &hover) && hover.key;
    menu_mouse_cursor(hot || (hot_button && hot_button != HUD_PANEL));
    return hot_button;
}

static void submit(unsigned frame, int action, int x, int y) {
    menus_queue(action, x, y);
    inputlog_record_menu(frame, action, x, y);
}

/* Use the same recorded actions as the pointer. Some scenes (intro,
 * briefings) have no Options handler, so pause those in the frontend. */
int menu_escape(unsigned frame) {
    pressing = 0;
    switch (menus_screen()) {
    case MENU_TITLE:
        submit(frame, MENU_CLICK, 160, 172);
        return 0;
    case MENU_BUILD: case MENU_PORT: case MENU_CONFIRM:
    case MENU_PASSWORD: case MENU_MISSION: case MENU_OPTIONS:
        submit(frame, MENU_BACK, 160, 196);
        return 0;
    case MENU_NONE:
        if (menus_enabled() && battle_active()) {
            hud_action(frame, OPEN_OPTIONS, 0);
            return 0;
        }
        break;
    default: break;
    }
    return MENU_PAUSE;
}

int menu_mouse_event(SDL_Renderer *ren, const SDL_Event *e, unsigned frame, int *dialog) {
    if (!menus_enabled()) return 0;
    if (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
        menu_mouse_cancel();
    enum menu_screen screen = menus_screen();
    if (e->type == SDL_MOUSEWHEEL && !screen) {
        int wx, wy;
        SDL_GetMouseState(&wx, &wy);
        int hud = over_button(ren, wx, wy);
        if (hud) {
            double steps = wheel_steps(&e->wheel);
            if (steps && hud != HUD_MENU && hud != HUD_REPEAT) turn_page(steps > 0 ? -1 : 1);
            return 1;
        }
    }
    if (e->type == SDL_MOUSEWHEEL && screen) {
        int wx, wy, x, y;
        SDL_GetMouseState(&wx, &wy);
        double steps = wheel_steps(&e->wheel);
        if (steps && display_pointer(ren, wx, wy, &x, &y))
            submit(frame, steps > 0 ? MENU_PREV : MENU_NEXT, x, y);
        return 1;
    }
    if (e->type != SDL_MOUSEBUTTONDOWN && e->type != SDL_MOUSEBUTTONUP) return 0;
    const SDL_MouseButtonEvent *b = &e->button;
    int x = b->x, y = b->y;
    if (b->button == SDL_BUTTON_RIGHT && screen && e->type == SDL_MOUSEBUTTONDOWN) {
        pressing = 0;
        if ((unsigned)x < 320 && (unsigned)y < 224) submit(frame, MENU_BACK, x, y);
        return 1;
    }
    int wx, wy;
    SDL_RenderLogicalToWindow(ren, x, y, &wx, &wy);
    int hud = screen ? HUD_NONE : over_button(ren, wx, wy);
    if (hud && e->type == SDL_MOUSEBUTTONDOWN) {
        battle_mouse_cancel();
        if (b->button == SDL_BUTTON_RIGHT && hud == HUD_REPEAT)
            hud_action(frame, REPEAT_BUILD, battle_producer());
    }
    if (b->button != SDL_BUTTON_LEFT) return (screen || hud) && e->type == SDL_MOUSEBUTTONDOWN;

    /* Capture the press. Releasing over another item cancels rather than
     * buying a different unit. Ignore blank clicks, including held ones. */
    if (e->type == SDL_MOUSEBUTTONDOWN) {
        pressed_screen = screen;
        pressed_hud = hud;
        press_mod = SDL_GetModState();
        pressing = hud || (menus_hit(x, y, &pressed) && pressed.key);
        if (screen && pressing && pressed.key >= MENU_DISPLAY && !menus_ready()) pressing = 0;
        return screen || hud;
    }
    if (!pressing) return 0;
    pressing = 0;
    if (screen != pressed_screen || hud != pressed_hud) return 1;
    if (hud == HUD_MENU) hud_action(frame, OPEN_OPTIONS, 0);
    else if (hud == HUD_PREV || hud == HUD_NEXT) turn_page(hud == HUD_PREV ? -1 : 1);
    else if (hud > 0) {
        enum battle_action action = press_mod & KMOD_SHIFT ? REMOVE_UNIT :
                                    press_mod & KMOD_CTRL ? FILTER_TYPE : ISOLATE_UNIT;
        hud_action(frame, action, hud - 1);
    } else if (screen) {
        struct menu_target t;
        if (menus_hit(x, y, &t) && t.index == pressed.index && t.key == pressed.key) {
            if (t.key >= MENU_DISPLAY) *dialog = t.key;
            else submit(frame, MENU_CLICK, x, y);
        }
    }
    return 1;
}

/* Composite into the appropriate layer before the SDL texture upload.
 * Match the original pixel grid even when the map is zoomed. */
static void pixel(int x, int y, unsigned rgb) {
    uint8_t *p;
    if (menus_screen() || skirmish.result) p = FB[y][x + render_world_offset()];
    else {
        p = render_hud->rgba[y][x];
        p[3] = 255;
    }
    p[0] = rgb >> 16;
    p[1] = rgb >> 8;
    p[2] = rgb;
}

/* Use the radar's blue rim and black field for the HUD control. */
static void hud_menu(void) {
    int x = button.x, y = button.y;
    for (int j = 0; j < button.h; j++)
        for (int i = 0; i < button.w; i++) {
            int dx = SDL_min(i, button.w - 1 - i), dy = SDL_min(j, button.h - 1 - j);
            if (dx + dy < 2) continue;
            int rim = !dx || !dy || dx + dy == 2;
            pixel(x + i, y + j, rim ? (hot_button == HUD_MENU ? MENU_CYAN : 0x0066cc) : MENU_BLACK);
        }
    menu_center(pixel, x + button.w / 2, y + 3, "MENU", hot_button == HUD_MENU ? MENU_CYAN : MENU_WHITE);
}

static void roster_box(int x, int y, int w, int h, unsigned color) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) pixel(x + i, ROSTER_TOP + y + j, color);
}

static void draw_roster(void) {
    unsigned old_lead = roster[0].id;
    roster_count = battle_members(roster);
    /* The sidebar already shows a single unit and its health. */
    if (roster_count < 2) {
        page = 0;
        return;
    }
    if (old_lead != roster[0].id) page = 0;
    page = SDL_min(page, (roster_count - 1) / PAGE);
    int rows = roster_count > COLS ? 2 : 1;
    columns = SDL_min(COLS, (roster_count + rows - 1) / rows);
    int width = render_hud->roster_w = SDL_max(columns, 3) * SLOT_W + PAD * 2;
    grid_x = (width - columns * SLOT_W) / 2;
    int height = render_hud->roster_h = rows * SLOT_H + HEADER + PAD;
    roster_box(0, 0, width, height, 0x0066cc);
    roster_box(1, 1, width - 2, height - 2, MENU_BLACK);
    char text[32];
    SDL_snprintf(text, sizeof text, "%d UNITS", roster_count);
    for (int i = page * PAGE; i < SDL_min(roster_count, (page + 1) * PAGE); i++) {
        const struct battle_member *u = &roster[i];
        int x = grid_x + (i % PAGE % columns) * SLOT_W;
        int y = HEADER + (i % PAGE / columns) * SLOT_H;
        int hover = hot_button == (int)u->id + 1;
        unsigned pct = u->max_hp ? SDL_min(100u, (u->hp * 100 + u->max_hp - 1) / u->max_hp) : 0;
        if (hover) {
            char name[13];
            uint32_t addr = m68k_read32(m68k_read32(UNIT_TYPES + 4 * u->type) + 2);
            unsigned j = 0;
            for (; j < sizeof name - 1 && m68k_read8(addr + j); j++)
                name[j] = SDL_toupper(m68k_read8(addr + j));
            name[j] = 0;
            SDL_snprintf(text, sizeof text, "%s %u%%", name, pct);
            if (SDL_strlen(text) * 8 + 12 > (unsigned)width)
                SDL_strlcpy(text, name, sizeof text);
            render_hud->roster_hover = u->id + 1;
        }
        roster_box(x, y, 34, 30, hover ? MENU_CYAN : i == 0 ? MENU_WHITE : 0x224477);
        roster_box(x + 1, y + 1, 32, 28, MENU_BLACK);
        render_hud_icon(u->icon, x + 1, ROSTER_TOP + y + 1);
        roster_box(x + 1, y + 26, 32, 2, 0x442222);
        roster_box(x + 1, y + 26, (32 * pct + 99) / 100, 2,
                   pct > 50 ? 0x44ee66 : pct > 25 ? 0xffcc22 : 0xff4422);
    }
    menu_text(pixel, 6, ROSTER_TOP + 4, text, MENU_WHITE);
    if (roster_count > PAGE) {
        int pages = (roster_count + PAGE - 1) / PAGE;
        SDL_snprintf(text, sizeof text, "%d/%d", page + 1, pages);
        menu_text(pixel, width - 40, ROSTER_TOP + 4, text, MENU_CYAN);
        menu_text(pixel, width - 52, ROSTER_TOP + 4, "<",
                  !page ? 0x444444 : hot_button == HUD_PREV ? MENU_CYAN : MENU_WHITE);
        menu_text(pixel, width - 12, ROSTER_TOP + 4, ">",
                  page + 1 == pages ? 0x444444 : hot_button == HUD_NEXT ? MENU_CYAN : MENU_WHITE);
    }
}

static void footer(int password) {
    /* Restore the terrain under the baked controller prompt. */
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 168; x++) {
            int index = password ? menu_desert[64 + y][72 + x] : menu_options_footer[y][x];
            pixel(72 + x, 192 + y, menu_palette[index]);
        }
    struct menu_target t;
    if (menus_hit(160, 196, &t))
        menu_center(pixel, t.x + t.w / 2, t.y + 4, "< BACK",
                    hot && hover.key == 'S' ? MENU_CYAN : MENU_WHITE);
    if (!password && menus_hit(220, 196, &t)) {
        int x = t.x + t.w / 2 - 40;
        menu_text(pixel, x, t.y + 4, "F9", MENU_CYAN);
        menu_text(pixel, x + 24, t.y + 4, "DISPLAY",
                  hot && hover.key == MENU_DISPLAY ? MENU_CYAN : MENU_WHITE);
    }
}

static Uint64 saved_until;

void menu_mouse_saved(void) { saved_until = SDL_GetTicks64() + 1400; }

void menu_mouse_paint(void) {
    if (!menus_enabled()) return;
    enum menu_screen screen = menus_screen();
    if (screen == MENU_NONE) {
        if (skirmish.result) {
            menu_center(pixel, 160, 8, skirmish.result == 1 ? "VICTORY" : "DEFEAT", MENU_CYAN);
            return;
        }
        if (render_hud && render_hud->visible && battle_active()) {
            hud_menu();
            draw_roster();
            if (hot_button == HUD_REPEAT)
                menu_text(pixel, 232, 32, "RMB REPEAT", MENU_CYAN);
            if (SDL_GetTicks64() < saved_until)
                menu_text(pixel, 228, 112, "GAME SAVED", MENU_CYAN);
        }
        return;
    }
    /* Wait for the game to finish fading in before adding bright controls. */
    if (!menus_ready()) return;
    if (screen == MENU_TITLE) {
        for (int i = 0; i < 2; i++) {
            int selected = hot && hover.key == (i ? MENU_SKIRMISH : MENU_LOAD);
            int y = 184 + 8 * i;
            if (selected) menu_text(pixel, 120, y, ">", MENU_WHITE);
            menu_text(pixel, 128, y, i ? "SKIRMISH" : "LOAD GAME", selected ? MENU_CYAN : MENU_WHITE);
        }
    }
    if (screen == MENU_MISSION) {
        if (skirmish.active) {
            menu_text(pixel, 32, 152, "RESTART BATTLE", MENU_WHITE);
            menu_text(pixel, 32, 168, "END SKIRMISH", MENU_WHITE);
        }
        if (SDL_GetTicks64() < saved_until) menu_center(pixel, 160, 120, "GAME SAVED", MENU_CYAN);
    }
    if (screen == MENU_PASSWORD) footer(1);
    if (screen == MENU_OPTIONS || screen == MENU_MISSION) {
        static const char *labels[] = {"SAVE GAME", "LOAD GAME", "EXIT GAME"};
        for (int i = 0; i < 3; i++) {
            int y = 136 + i * 16;
            struct menu_target t;
            if (!menus_hit(204, y, &t) || t.key < MENU_DISPLAY) continue;
            int selected = hot && hover.key == t.key;
            if (selected) menu_arrow(pixel, 184, y - 4);
            menu_text(pixel, 204, y, labels[i], selected ? MENU_CYAN : MENU_WHITE);
        }
        footer(0);
        for (int i = 3; i <= 4; i++) {
            int y = 40 + 16 * i, active = hot && hover.index == i;
            menu_center(pixel, 160, y, "<", active && hover.key == 'L' ? MENU_CYAN : MENU_WHITE);
            menu_center(pixel, 304, y, ">", active && hover.key == 'R' ? MENU_CYAN : MENU_WHITE);
        }
    }
}
