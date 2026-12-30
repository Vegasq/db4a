/* Local display settings. No emulated frames, input or game RAM are needed
 * to draw the dialog. SDL events already use the renderer's logical space. */
#include "settings.h"
#include "config.h"
#include "cursor.h"
#include "render.h"
#include "menu_art.h"
#include "menu_mouse.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int w, h;
} Size;
static const Size windows[] = {{640, 360},  {800, 450},   {960, 540},   {1024, 576},
                               {1200, 672}, {1280, 720},  {1366, 768},  {1440, 810},
                               {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
/* Six wheel notches double the magnification. A fractional wheel
 * delta can change the view by a single map pixel. Keep the chosen zoom
 * across window and mission changes, even if one map is too small. */
static int zoom_dirty;
static int uncapped_height;

static int width_limit(void) {
    int span = cursor_map_width();
    return span >= 320 && span <= FB_W ? span : FB_W;
}

static int height_limit(Size output) {
    int h = (int)lround((double)width_limit() * output.h / SDL_max(output.w, 1));
    return SDL_clamp(h, 224, FB_H);
}

static double zoom_height(Size output, double height, double steps) {
    return SDL_clamp(height * exp2(-steps / 6.0), 224.0, (double)height_limit(output));
}

static Size zoom_view(Size output, double height) {
    int h = SDL_min((int)lround(height), height_limit(output));
    int w = (int)lround((double)h * output.w / SDL_max(output.h, 1));
    return (Size){SDL_clamp(w, 320, width_limit()), h};
}

double wheel_steps(const SDL_MouseWheelEvent *wheel) {
    double steps = wheel->y;
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (wheel->preciseY && isfinite(wheel->preciseY)) steps = wheel->preciseY;
#endif
    return wheel->direction == SDL_MOUSEWHEEL_FLIPPED ? -steps : steps;
}

enum { RESOLUTION, MODE, VIEW, ROWS };
enum { NONE, PREV, NEXT, CANCEL, APPLY };
typedef struct {
    Size window, desktop, limit, view;
    int fullscreen, fixed_view;
    int row, hover;
    double height;
    const char *error;
} Panel;

static Size usable(int display) {
    SDL_Rect r;
    if (SDL_GetDisplayUsableBounds(display, &r) != 0) return (Size){16384, 16384};
    return (Size){r.w, r.h};
}

void settings_window_size(int scale, int explicit_scale, int *w, int *h) {
    const char *pref = cfg("DB4A_WINDOW");
    char extra;
    int x, y;
    if (!explicit_scale && pref && sscanf(pref, "%5d%*[xX]%5d%c", &x, &y, &extra) == 2 && x >= 320 &&
        y >= 224 && x <= 16384 && y <= 16384) {
        Size max = usable(0);
        *w = SDL_min(x, max.w);
        *h = SDL_min(y, max.h);
    } else {
        Size max = usable(0);
        *w = SDL_min(fb_width * scale, max.w);
        *h = SDL_min(fb_height * scale, max.h);
    }
}

static int same(Size a, Size b) {
    return a.w == b.w && a.h == b.h;
}

static int before(Size a, Size b) {
    return a.w < b.w || (a.w == b.w && a.h < b.h);
}

/* Keep a custom startup or hand-resized size in the sorted choices. */
static Size cycle(Size cur, Size original, const Size *list, int n, Size max, int dir) {
    Size next = cur, wrap = cur;
    for (int i = 0; i <= n; i++) {
        Size v = i == n ? original : list[i];
        if (i < n && (v.w > max.w || v.h > max.h)) continue;
        if (dir > 0) {
            if (before(cur, v) && (same(next, cur) || before(v, next))) next = v;
            if (before(v, wrap)) wrap = v;
        } else {
            if (before(v, cur) && (same(next, cur) || before(next, v))) next = v;
            if (before(wrap, v)) wrap = v;
        }
    }
    return same(next, cur) ? wrap : next;
}

static int locked(const Panel *p, int row) {
    return (row == RESOLUTION && p->fullscreen) || (row == VIEW && p->fixed_view);
}

static void change(Panel *p, const Panel *start, double dir) {
    p->error = NULL;
    if (!dir || locked(p, p->row)) return;
    if (p->row == MODE) p->fullscreen = !p->fullscreen;
    if (p->row == RESOLUTION)
        p->window = cycle(p->window, start->window, windows, SDL_arraysize(windows), p->limit, dir);
    Size output = p->fullscreen ? p->desktop : p->window;
    if (p->row == VIEW) p->height = zoom_height(output, p->height, dir);
    if (!p->fixed_view && (p->row == VIEW || start->view.w != 320 || start->view.h != 224))
        p->view = zoom_view(output, p->height);
}

/* Like Options, Display is a fixed screen, independent of the battlefield. */
enum { W = 320, H = 224, TOP = 40, STEP = 24, LEFT = 160, RIGHT = 304, FOOT = 192 };
static Uint32 pixels[H][W];

static void pixel(int x, int y, unsigned rgb) {
    pixels[y][x] = rgb;
}

static void paint(const Panel *p) {
    static const char *names[] = {"RESOLUTION", "DISPLAY MODE", "MAP ZOOM"};
    static const char *tips[] = {"WINDOW SIZE IN PIXELS", "F11 TOGGLES FULLSCREEN",
                                 "USE THE MOUSE WHEEL TO ZOOM"};
    menu_background(pixels);
    menu_center(pixel, W / 2, 16, "DISPLAY SETTINGS", MENU_WHITE);
    for (int i = 0; i < ROWS; i++) {
        int y = TOP + i * STEP, active = i == p->row, off = locked(p, i);
        unsigned ink = off ? MENU_GREY : MENU_WHITE;
        if (active) menu_arrow(pixel, 12, y - 4);
        menu_text(pixel, 32, y, names[i], ink);
        if (!off) {
            menu_center(pixel, LEFT, y, "<", active && p->hover == PREV ? MENU_CYAN : ink);
            menu_center(pixel, RIGHT, y, ">", active && p->hover == NEXT ? MENU_CYAN : ink);
        }
        Size v = i == VIEW ? p->view : p->fullscreen ? p->desktop : p->window;
        char value[32];
        if (i == VIEW)
            snprintf(value, sizeof value, "%ld%%", lround(100.0 * MAP_HEIGHT_100 / v.h));
        else
            snprintf(value, sizeof value, "%d X %d", v.w, v.h);
        menu_center(pixel, (LEFT + RIGHT) / 2, y,
                    i == MODE ? (p->fullscreen ? "FULLSCREEN" : "WINDOWED") : value,
                    off ? MENU_GREY : MENU_CYAN);
    }
    const char *tip = locked(p, p->row) ? (p->row == VIEW ? "ZOOM FIXED DURING RECORD OR REPLAY"
                                                          : "FULLSCREEN USES DESKTOP RESOLUTION")
                                        : tips[p->row];
    menu_center(pixel, W / 2, 112, p->error ? p->error : tip, p->error ? MENU_CYAN : MENU_WHITE);
    menu_text(pixel, 40, FOOT, "ESC", MENU_CYAN);
    menu_text(pixel, 72, FOOT, "CANCEL", p->hover == CANCEL ? MENU_CYAN : MENU_WHITE);
    menu_text(pixel, 192, FOOT, "ENTER", MENU_CYAN);
    menu_text(pixel, 240, FOOT, "APPLY", p->hover == APPLY ? MENU_CYAN : MENU_WHITE);
}

static SDL_Texture *hud;

int display_init_hud(SDL_Renderer *ren) {
    static struct hud_layer layer;
    hud = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, 320, 224);
    if (!hud || SDL_SetTextureBlendMode(hud, SDL_BLENDMODE_BLEND)) {
        display_close_hud();
        return -1;
    }
    render_hud = &layer;
    return 0;
}

void display_close_hud(void) {
    render_hud = NULL;
    if (hud) SDL_DestroyTexture(hud);
    hud = NULL;
}

void display_upload(SDL_Texture *game) {
    SDL_Rect region = {0, 0, fb_width, fb_height};
    SDL_UpdateTexture(game, &region, FB, FB_W * 3);
    if (render_hud && render_hud->visible)
        SDL_UpdateTexture(hud, NULL, render_hud->rgba, sizeof render_hud->rgba[0]);
}

/* Crop fixed compositions before fitting them to the display. */
static SDL_Rect source(void) {
    if (render_widescreen_gameplay()) return (SDL_Rect){0, 0, fb_width, fb_height};
    return (SDL_Rect){(fb_width - 320) / 2, 0, 320, 224};
}

static int set_viewport(SDL_Renderer *ren, SDL_Rect src) {
    int w, h;
    SDL_RenderGetLogicalSize(ren, &w, &h);
    if ((w != src.w || h != src.h) && SDL_RenderSetLogicalSize(ren, src.w, src.h)) return -1;
    /* If the view is larger than a window, a forced 1x scale crops both
     * the battlefield and the F9 controls. Restore integer scaling on resize. */
    static int integer = -1;
    if (integer < 0) integer = cfg_bool("DB4A_INTEGER", 0);
    if (integer && !SDL_GetRendererOutputSize(ren, &w, &h)) {
        SDL_bool fit = w >= src.w && h >= src.h ? SDL_TRUE : SDL_FALSE;
        if (SDL_RenderGetIntegerScale(ren) != fit) SDL_RenderSetIntegerScale(ren, fit);
    }
    return 0;
}

int display_menu_viewport(SDL_Renderer *ren) {
    return set_viewport(ren, (SDL_Rect){0, 0, W, H});
}

static double hud_scale(int w, int h) {
    return SDL_min(w / 320.0, h / (double)MAP_HEIGHT_100);
}

SDL_Rect display_sidebar(int w, int h) {
    double scale = hud_scale(w, h);
    int width = (int)lround(96 * scale);
    return (SDL_Rect){w - width, 0, width, (int)lround(224 * scale)};
}

SDL_Rect display_roster(int w, int h) {
    double scale = hud_scale(w, h);
    int width = (int)lround(render_hud->roster_w * scale);
    int height = (int)lround(render_hud->roster_h * scale);
    int x = (w - width) / 2, y = h - height - (int)lround(8 * scale);
    SDL_Rect side = display_sidebar(w, h);
    if (y < side.h) x = SDL_min(x, side.x - width);
    return (SDL_Rect){x, y, width, height};
}

static double map_scale(SDL_Renderer *ren, int w, int h) {
    double scale = SDL_min(w / (double)fb_width, h / (double)fb_height);
    return SDL_RenderGetIntegerScale(ren) && scale >= 1 ? floor(scale) : scale;
}

void display_frame(SDL_Renderer *ren, SDL_Texture *game) {
    int w, h;
    if (render_hud && !SDL_GetRendererOutputSize(ren, &w, &h) && w > 0 && h > 0)
        render_hud->map_pixels_per_hud = hud_scale(w, h) / map_scale(ren, w, h);
    render_frame();
    menu_mouse_paint();
    display_upload(game);
}

void display_game(SDL_Renderer *ren, SDL_Texture *game) {
    SDL_Rect src = source();
    set_viewport(ren, src);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, game, &src, NULL);
    if (!render_hud || !render_hud->visible) return;

    /* The HUD uses output pixels independently of the map zoom.
     * Restore the map transform for input and F9. */
    int w, h;
    if (SDL_GetRendererOutputSize(ren, &w, &h) || w <= 0 || h <= 0) return;
    double scale = hud_scale(w, h), map = map_scale(ren, w, h);
    Uint8 r, g, b;
    SDL_GetTextureColorMod(game, &r, &g, &b);
    SDL_SetTextureColorMod(hud, r, g, b);
    if (SDL_RenderSetLogicalSize(ren, 0, 0)) return;
    for (unsigned i = 0; i < render_hud->count; i++) {
        const struct hud_gauge *bar = &render_hud->gauges[i];
        SDL_Rect art = {bar->u, bar->v, GAUGE_W, bar->h};
        SDL_Rect rect = {0, 0, (int)lround(GAUGE_W * scale), (int)lround(bar->h * scale)};
        rect.x = (int)lround(w * 0.5 + (bar->x - fb_width * 0.5) * map) - rect.w / 2;
        rect.y = (int)lround(h * 0.5 + (bar->top - fb_height * 0.5) * map - scale) - rect.h;
        SDL_RenderCopy(ren, hud, &art, &rect);
    }
    SDL_Rect side = {224, 0, 96, 224};
    SDL_Rect dest = display_sidebar(w, h);
    SDL_RenderCopy(ren, hud, &side, &dest);
    if (render_hud->roster_w) {
        SDL_Rect roster = {0, ROSTER_TOP, render_hud->roster_w, render_hud->roster_h};
        dest = display_roster(w, h);
        SDL_RenderCopy(ren, hud, &roster, &dest);
    }
    if (render_hud->warning) {
        SDL_Rect warning = {112, 112, 88, 8};
        dest.w = (int)lround(warning.w * scale);
        dest.h = (int)lround(warning.h * scale);
        dest.x = (w - dest.w) / 2;
        dest.y = (h - dest.h) / 2;
        SDL_RenderCopy(ren, hud, &warning, &dest);
    }
    set_viewport(ren, src);
}

int display_pointer(SDL_Renderer *ren, int wx, int wy, int *px, int *py) {
    float gx, gy;
    SDL_RenderWindowToLogical(ren, wx, wy, &gx, &gy);
    SDL_Rect src = source();
    *px = (int)gx + src.x - render_world_offset();
    *py = (int)gy;
    return gx >= 0 && gx < src.w && gy >= 0 && gy < src.h;
}

static int resize_view(SDL_Renderer *ren, Size view) {
    Size old = {fb_width, fb_height};
    fb_width = view.w;
    fb_height = view.h;
    if (set_viewport(ren, source()) == 0) return 0;
    fb_width = old.w;
    fb_height = old.h;
    set_viewport(ren, source());
    return -1;
}

void display_fit_map(SDL_Renderer *ren) {
    Size output;
    if (!render_widescreen_gameplay() || !cursor_map_width() ||
        SDL_GetRendererOutputSize(ren, &output.w, &output.h) || output.w <= 0 || output.h <= 0)
        return;
    int desired = uncapped_height ? uncapped_height : fb_height;
    Size view = zoom_view(output, desired);
    if ((view.w != fb_width || view.h != fb_height) && resize_view(ren, view)) return;
    uncapped_height = view.h < desired ? desired : 0;
    /* The radar starts at HUD x=240. Pass its inset in world pixels. */
    double scale = hud_scale(output.w, output.h) / map_scale(ren, output.w, output.h);
    cursor_fit_view((int)lround(80 * scale));
}

int display_zoom(SDL_Renderer *ren, int wx, int wy, double steps) {
    static double height;
    Size output;
    int x, y, new_x, new_y;
    if (!steps || !isfinite(steps) || SDL_GetRendererOutputSize(ren, &output.w, &output.h) ||
        output.w <= 0 || output.h <= 0 || !display_pointer(ren, wx, wy, &x, &y)) return 0;

    /* Keep subpixel deltas between events, including direction reversals. */
    if (lround(height) != fb_height) height = fb_height;
    height = zoom_height(output, height, steps);
    if (lround(height) == fb_height) return 0;
    Size view = zoom_view(output, height);
    if (resize_view(ren, view)) {
        fprintf(stderr, "zoom: %s\n", SDL_GetError());
        return 0;
    }
    /* Convert the same window pixel twice. This also accounts for black
       borders and the original 320 pixels being anchored on the right. */
    display_pointer(ren, wx, wy, &new_x, &new_y);
    cursor_zoom(x - new_x, y - new_y);
    uncapped_height = 0;
    zoom_dirty = 1;
    return 1;
}

static int hit(Panel *p, int x, int y) {
    if (x < 8 || x >= W - 4) return NONE;
    for (int i = 0; i < ROWS; i++) {
        if (abs(y - (TOP + i * STEP + 4)) >= STEP / 2) continue;
        p->row = i;
        if (abs(x - LEFT) < 12) return PREV;
        if (abs(x - RIGHT) < 12) return NEXT;
    }
    if (abs(y - (FOOT + 4)) < 12) {
        if (x >= 24 && x < 136) return CANCEL;
        if (x >= 176 && x < 296) return APPLY;
    }
    return NONE;
}

static Size windowed;
static int borderless, old_x, old_y;

int settings_is_fullscreen(SDL_Window *win) {
    return borderless || (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN);
}

int settings_fullscreen(SDL_Window *win, int on) {
    if (on) {
        SDL_GetWindowSize(win, &windowed.w, &windowed.h);
        SDL_GetWindowPosition(win, &old_x, &old_y);
    }
    if (!on && borderless) {
        SDL_SetWindowBordered(win, SDL_TRUE);
        SDL_SetWindowSize(win, windowed.w, windowed.h);
        SDL_SetWindowPosition(win, old_x, old_y);
        borderless = 0;
        return 0;
    }
    int result = SDL_SetWindowFullscreen(win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    /* X11 without a window manager can acknowledge the fullscreen request
     * but leave the window unchanged. Cover that display without a mode switch. */
    if (on && !settings_is_fullscreen(win) && !strcmp(SDL_GetCurrentVideoDriver(), "x11")) {
        SDL_Rect bounds;
        if (SDL_GetDisplayBounds(SDL_GetWindowDisplayIndex(win), &bounds)) return -1;
        SDL_SetWindowBordered(win, SDL_FALSE);
        SDL_SetWindowPosition(win, bounds.x, bounds.y);
        SDL_SetWindowSize(win, bounds.w, bounds.h);
        borderless = 1;
        return 0;
    }
    return result;
}

static int save_display(const Panel *p, const Panel *start) {
    char w[16], h[16], window[32];
    struct cfg_change list[5] = {0};
    int n = 0;
    if (p->fullscreen != start->fullscreen)
        list[n++] = (struct cfg_change){"fullscreen", p->fullscreen ? "1" : "0"};
    if (!same(p->window, start->window) || zoom_dirty || !same(p->view, start->view)) {
        snprintf(window, sizeof window, "%dx%d", p->window.w, p->window.h);
        list[n++] = (struct cfg_change){"window", window};
    }
    if (zoom_dirty || !same(p->view, start->view)) {
        snprintf(w, sizeof w, "%d", p->view.w);
        snprintf(h, sizeof h, "%d", p->view.h);
        list[n++] = (struct cfg_change){"wide", w};
        list[n++] = (struct cfg_change){"tall", h};
    }
    return n ? cfg_save(list) : 0;
}

static int apply(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *game, const Panel *p,
                 const Panel *start) {
    int changed = !same(p->view, start->view);
    if (changed && resize_view(ren, p->view)) return -1;
    if (p->fullscreen != start->fullscreen && settings_fullscreen(win, p->fullscreen)) {
        if (changed) resize_view(ren, start->view);
        return -1;
    }
    if (p->fullscreen) windowed = p->window;
    if (!p->fullscreen && (!same(p->window, start->window) || start->fullscreen)) {
        SDL_RestoreWindow(win);
        SDL_SetWindowSize(win, p->window.w, p->window.h);
        int pos = SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetWindowDisplayIndex(win));
        SDL_SetWindowPosition(win, pos, pos);
    }
    if (changed) {
        /* An explicit menu zoom uses the centre of the map as its anchor. */
        uncapped_height = 0;
        cursor_zoom((p->view.w - start->view.w) / 2, (start->view.h - p->view.h) / 2);
        display_frame(ren, game);
    }
    printf("display: %s %dx%d, game view %dx%d\n", p->fullscreen ? "fullscreen" : "window",
           p->fullscreen ? p->desktop.w : p->window.w, p->fullscreen ? p->desktop.h : p->window.h,
           fb_width, fb_height);
    if (save_display(p, start)) {
        fprintf(stderr, "Could not save display settings\n");
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Display settings",
                                 "The display changed, but the settings file could not be saved.", win);
    } else zoom_dirty = 0;
    return 0;
}

static int key_action(Panel *p, SDL_Keycode key) {
    p->hover = NONE;
    switch (key) {
    case SDLK_ESCAPE:
    case SDLK_F9:
        return CANCEL;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return APPLY;
    case SDLK_UP:
        p->row = (p->row + ROWS - 1) % ROWS;
        break;
    case SDLK_DOWN:
    case SDLK_TAB:
        p->row = (p->row + 1) % ROWS;
        break;
    case SDLK_LEFT:
        return PREV;
    case SDLK_RIGHT:
        return NEXT;
    case SDLK_F11:
        p->row = MODE;
        return NEXT;
    }
    return NONE;
}

enum { PAUSE_BACK = 1, PAUSE_EXIT };

static int pause_hit(int x, int y) {
    if (x < 104 || x >= 216) return NONE;
    if (y >= 72 && y < 88) return PAUSE_BACK;
    if (y >= 96 && y < 112) return PAUSE_EXIT;
    return NONE;
}

/* The intro, replays and a paused machine can't run native Options.
 * Keep this menu entirely outside the simulation and its input log. */
int pause_dialog(SDL_Renderer *ren) {
    SDL_Texture *menu = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888,
                                          SDL_TEXTUREACCESS_STREAMING, W, H);
    if (!menu) return 1;
    int cursor = SDL_ShowCursor(SDL_QUERY);
    SDL_ShowCursor(SDL_ENABLE);
    int choice = PAUSE_BACK, pressed = NONE, running = 1;
    for (;;) {
        if (display_menu_viewport(ren)) break;
        menu_background(pixels);
        menu_center(pixel, 160, 32, "GAME MENU", MENU_WHITE);
        menu_arrow(pixel, 104, choice == PAUSE_BACK ? 72 : 96);
        menu_text(pixel, 128, 76, "BACK", choice == PAUSE_BACK ? MENU_CYAN : MENU_WHITE);
        menu_text(pixel, 128, 100, "EXIT GAME", choice == PAUSE_EXIT ? MENU_CYAN : MENU_WHITE);
        SDL_UpdateTexture(menu, NULL, pixels, sizeof pixels[0]);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, menu, NULL, NULL);
        SDL_RenderPresent(ren);

        SDL_Event e;
        if (!SDL_WaitEvent(&e)) break;
        int action = NONE;
        if (e.type == SDL_QUIT) action = PAUSE_EXIT;
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            switch (e.key.keysym.sym) {
            case SDLK_ESCAPE: action = PAUSE_BACK; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: action = choice; break;
            case SDLK_UP: case SDLK_DOWN: case SDLK_TAB:
                choice = choice == PAUSE_BACK ? PAUSE_EXIT : PAUSE_BACK;
                break;
            }
        }
        if (e.type == SDL_MOUSEMOTION) {
            int hover = pause_hit(e.motion.x, e.motion.y);
            if (hover) choice = hover;
            menu_mouse_cursor(hover != NONE);
        }
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            if (e.button.button == SDL_BUTTON_RIGHT) action = PAUSE_BACK;
            if (e.button.button == SDL_BUTTON_LEFT) pressed = pause_hit(e.button.x, e.button.y);
        }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            if (pressed == pause_hit(e.button.x, e.button.y)) action = pressed;
            pressed = NONE;
        }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            pressed = NONE;
        if (action) { running = action == PAUSE_BACK; break; }
    }
    menu_mouse_cursor(0);
    SDL_ShowCursor(cursor);
    SDL_DestroyTexture(menu);
    return running;
}

int settings_dialog(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *game, int fixed_view) {
    int display = SDL_GetWindowDisplayIndex(win);
    Panel p = {.view = {fb_width, fb_height},
               .height = fb_height,
               .limit = usable(display),
               .fullscreen = settings_is_fullscreen(win),
               .fixed_view = fixed_view};
    p.desktop = p.limit;
    SDL_DisplayMode mode;
    if (!SDL_GetDesktopDisplayMode(display, &mode)) p.desktop = (Size){mode.w, mode.h};
    if (!p.fullscreen)
        SDL_GetWindowSize(win, &windowed.w, &windowed.h);
    else
        p.row = MODE;
    p.window = windowed;
    const Panel start = p;
    SDL_Texture *menu =
        SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, W, H);
    if (!menu) {
        fprintf(stderr, "settings: %s\n", SDL_GetError());
        return 1;
    }
    int cursor = SDL_ShowCursor(SDL_QUERY);
    SDL_ShowCursor(SDL_ENABLE);
    int running = 1, pressed = NONE, pressed_row = -1;
    int redraw = 1;
    while (running) {
        if (redraw) {
            if (display_menu_viewport(ren)) {
                fprintf(stderr, "settings viewport: %s\n", SDL_GetError());
                break;
            }
            paint(&p);
            SDL_UpdateTexture(menu, NULL, pixels, sizeof pixels[0]);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, menu, NULL, NULL);
            SDL_RenderPresent(ren);
        }

        SDL_Event e;
        if (!SDL_WaitEvent(&e)) break;
        int action = NONE;
        int old_row = p.row, old_hover = p.hover;
        if (e.type == SDL_QUIT) running = 0;
        if (e.type == SDL_KEYDOWN && !e.key.repeat) action = key_action(&p, e.key.keysym.sym);
        if (e.type == SDL_MOUSEMOTION) p.hover = hit(&p, e.motion.x, e.motion.y);
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_RIGHT) action = CANCEL;
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            pressed = hit(&p, e.button.x, e.button.y);
            pressed_row = p.row;
        }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            int released = hit(&p, e.button.x, e.button.y);
            if (released == pressed && (released == CANCEL || released == APPLY || p.row == pressed_row))
                action = released;
            pressed = NONE;
        }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            pressed = p.hover = NONE;
        menu_mouse_cursor(p.hover == APPLY || p.hover == CANCEL ||
                          (p.hover != NONE && !locked(&p, p.row)));
        if (e.type == SDL_MOUSEWHEEL && p.row == VIEW)
            change(&p, &start, wheel_steps(&e.wheel));
        redraw = e.type == SDL_MOUSEWHEEL || action != NONE || old_row != p.row ||
                 old_hover != p.hover || e.type == SDL_WINDOWEVENT;
        if (action == CANCEL) break;
        if (action == PREV || action == NEXT) change(&p, &start, action == NEXT ? 1 : -1);
        if (action == APPLY) {
            if (!apply(win, ren, game, &p, &start)) break;
            fprintf(stderr, "display: %s\n", SDL_GetError());
            p.error = "COULD NOT APPLY DISPLAY SETTINGS";
        }
    }
    menu_mouse_cursor(0);
    SDL_DestroyTexture(menu);
    SDL_ShowCursor(cursor);
    /* P may have already paused play. Restore the picture even in that case. */
    display_game(ren, game);
    SDL_RenderPresent(ren);
    return running;
}
