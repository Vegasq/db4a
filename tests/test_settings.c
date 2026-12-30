/* Exercise the real SDL dialog with the dummy driver, including mouse hits
 * in logical coordinates. Run in a disposable directory via check-settings. */
#include "settings.h"
#include "frame_clock.h"
#include "config.h"
#include "render.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int fb_width = 400, fb_height = 224;
uint8_t FB[FB_H][FB_W][3];
struct hud_layer *render_hud;
void menu_mouse_paint(void) {}
void menu_mouse_cursor(int want_hand) { (void)want_hand; }
static int draws;
static int cam_x, cam_y;
void cursor_zoom(int dx, int dy) { cam_x += dx; cam_y += dy; }
static int battlefield = 1, span = FB_W;
int cursor_map_width(void) { return battlefield ? span : 0; }
void cursor_fit_view(int radar_inset) { (void)radar_inset; }
int render_widescreen_gameplay(void) { return battlefield; }
int render_world_offset(void) { return (fb_width - 320) / (battlefield ? 1 : 2); }
void render_frame(void) {
    draws++;
}

static void key(SDL_Keycode k) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    assert(SDL_PushEvent(&e) == 1);
}
static void click(int x, int y) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_MOUSEBUTTONDOWN;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.state = SDL_PRESSED;
    e.button.x = x;
    e.button.y = y;
    assert(SDL_PushEvent(&e) == 1);
    e.type = SDL_MOUSEBUTTONUP;
    e.button.state = SDL_RELEASED;
    assert(SDL_PushEvent(&e) == 1);
}
static void check_file(const char *expect) {
    FILE *f = fopen("db4a.conf", "rb");
    char file[512] = {0};
    assert(f && fread(file, 1, sizeof file, f) == strlen(expect));
    assert(!strcmp(file, expect));
    fclose(f);
}

/* Read the presented pixels. A 64-square radar should cover the same
 * 128-square output rectangle, including when it lies in a side border. */
static void check_hud(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *game) {
    SDL_SetWindowSize(win, 1200, 672);
    SDL_PumpEvents();
    assert(!display_init_hud(ren));
    render_hud->visible = 1;
    render_hud->roster_w = 152;
    render_hud->roster_h = 83;
    for (int y = ROSTER_TOP; y < ROSTER_TOP + 83; y++)
        memset(render_hud->rgba[y], 255, 152 * 4);
    for (int y = 144; y < 208; y++)
        memset(render_hud->rgba[y][240], 255, 64 * 4);
    render_hud->count = 1;
    for (int y = 0; y < GAUGE_H; y++)
        memset(render_hud->rgba[y][0], 255, GAUGE_W * 4);
    const int views[][2] = {{400, 224}, {600, 336}, {1024, 1024}, {1820, 1024}};
    static Uint8 screen[672][1200][4];
    for (unsigned i = 0; i < SDL_arraysize(views); i++) {
        fb_width = views[i][0];
        fb_height = views[i][1];
        render_hud->gauges[0] = (struct hud_gauge){fb_width / 2, fb_height / 2, GAUGE_H, 0, 0};
        display_upload(game);
        display_game(ren, game);
        int x, y;
        assert(display_pointer(ren, 600, 336, &x, &y));
        assert(abs(x - (320 - fb_width / 2)) <= 1 && abs(y - fb_height / 2) <= 1);
        assert(!SDL_RenderSetLogicalSize(ren, 0, 0));
        assert(!SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_RGBA32, screen, sizeof screen[0]));
        for (y = 0; y < 672; y++)
            for (x = 0; x < 1200; x++) {
                int radar = x >= 1040 && x < 1168 && y >= 288 && y < 416;
                int gauge = x >= 586 && x < 614 && y >= 322 && y < 334;
                int roster = x >= 448 && x < 752 && y >= 490 && y < 656;
                assert(screen[y][x][0] == (radar || gauge || roster ? 255 : 0));
            }
    }
    render_hud->count = 0;
    render_hud->roster_w = render_hud->roster_h = 0;
    display_game(ren, game);
    SDL_RenderPresent(ren);
}
/* A legacy square zoom setting must fill the 4K output on both map sizes.
 * The title screen uses the original aspect ratio in the very same window. */
static void check_4k(SDL_Window *win, SDL_Renderer *ren) {
    SDL_SetWindowSize(win, 3840, 2160);
    SDL_PumpEvents();
    fb_width = fb_height = 1024;
    SDL_Texture *game = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24,
                                          SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);
    assert(game);
    int w, h, x, y;
    display_fit_map(ren);
    display_game(ren, game);
    SDL_RenderGetLogicalSize(ren, &w, &h);
    assert(w == 1820 && h == 1024);
    assert(display_pointer(ren, 200, 1080, &x, &y));
    assert(abs(x + 1500 - 95) <= 1 && y == 512);
    assert(display_pointer(ren, 3650, 2140, &x, &y));
    assert(abs(x + 1500 - 1730) <= 1 && y == 1014);
    /* No viewport can be wider than the playable terrain. The zoom
     * preference comes back on the next large battlefield. */
    span = 1024;
    display_fit_map(ren);
    assert(fb_width == 1024 && fb_height == 576);
    assert(display_pointer(ren, 200, 1080, &x, &y));
    assert(x == 53 - 704 && y == 288);
    assert(!display_zoom(ren, 1920, 1080, -1));
    span = FB_W;
    display_fit_map(ren);
    assert(fb_width == 1820 && fb_height == 1024);
    SDL_SetWindowSize(win, 2560, 1080);
    SDL_PumpEvents();
    display_fit_map(ren);
    assert(fb_width == 1984 && fb_height == 837);
    SDL_SetWindowSize(win, 3840, 2160);
    SDL_PumpEvents();
    display_fit_map(ren);
    /* Six wheel detents double zoom without moving the world target. */
    assert(display_pointer(ren, 1579, 1477, &x, &y));
    int world_x = cam_x + x, world_y = cam_y + y;
    assert(display_zoom(ren, 1579, 1477, 6));
    assert(fb_width == 910 && fb_height == 512);
    assert(display_pointer(ren, 1579, 1477, &x, &y));
    assert(x + cam_x == world_x && y + cam_y == world_y);
    assert(display_zoom(ren, 1579, 1477, 0.5));
    assert(fb_height > 456 && fb_height < 512);
    assert(display_zoom(ren, 1579, 1477, -6.5));
    assert(fb_width == 1820 && fb_height == 1024);
    assert(display_zoom(ren, 200, 1000, 1));
    assert(display_zoom(ren, 200, 1000, -1));
    assert(!display_zoom(ren, 1920, 1080, -100));
    SDL_GetWindowSize(win, &w, &h);
    assert(w == 3840 && h == 2160);
    SDL_MouseWheelEvent wheel = {0};
    wheel.y = 1;
    assert(wheel_steps(&wheel) == 1);
    wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    assert(wheel_steps(&wheel) == -1);
#if SDL_VERSION_ATLEAST(2, 0, 18)
    wheel.preciseY = 0.25f;
    assert(wheel_steps(&wheel) == -0.25);
#endif
    battlefield = 0;
    display_game(ren, game);
    SDL_RenderGetLogicalSize(ren, &w, &h);
    assert(w == 320 && h == 224);
    assert(display_pointer(ren, 1920, 1650, &x, &y));
    assert(x >= 159 && x <= 160 && y >= 170 && y <= 171);
    assert(!display_pointer(ren, 300, 1080, &x, &y));
    /* Right-click cancels a pending zoom without leaving Options. */
    click(304, 92);
    SDL_Event back = {.type = SDL_MOUSEBUTTONDOWN};
    back.button.button = SDL_BUTTON_RIGHT;
    assert(SDL_PushEvent(&back) == 1);
    assert(settings_dialog(win, ren, game, 0));
    assert(fb_width == 1820 && fb_height == 1024);
    /* F9 controls are now relative to 320x224, even at maximum game view. */
    click(304, 92);
    click(256, 196);
    assert(settings_dialog(win, ren, game, 0));
    assert(fb_width == 1621 && fb_height == 912);
    SDL_RenderGetLogicalSize(ren, &w, &h);
    assert(w == 320 && h == 224);
    battlefield = 1;
    display_game(ren, game);
    SDL_RenderGetLogicalSize(ren, &w, &h);
    assert(w == 1621 && h == 912);
    /* A gameplay wheel change is temporary. Applying an otherwise unchanged
     * dialog saves it, and the zoom row also accepts wheel input directly. */
    assert(display_zoom(ren, 1920, 1080, 6));
    assert(fb_height == 456 && !strcmp(cfg("DB4A_TALL"), "912"));
    key(SDLK_RETURN);
    assert(settings_dialog(win, ren, game, 0));
    assert(!strcmp(cfg("DB4A_TALL"), "456"));
    key(SDLK_UP);
    SDL_Event scroll;
    SDL_zero(scroll);
    scroll.type = SDL_MOUSEWHEEL;
    scroll.wheel.y = -6;
    assert(SDL_PushEvent(&scroll) == 1);
    key(SDLK_RETURN);
    assert(settings_dialog(win, ren, game, 0));
    assert(fb_width == 1621 && fb_height == 912);
    SDL_DestroyTexture(game);
}

/* Simulate ten seconds with a 32 ms renderer. Audio must still advance
 * at PAL rate, even when the display can't present every game frame. */
static void check_pacing(void) {
    double now = 0, deadline = 0;
    int draws_done = 0;
    for (int i = 0; i < 497; i++) {
        now += 1;
        if (frame_due_for_display(&deadline, now, 12288, 4096, 0)) {
            draws_done++;
            now += 32;
        }
        if (now < deadline) now = deadline;
    }
    assert(now >= 9999 && now < 10035);
    assert(draws_done > 250 && draws_done < 320);
    assert(frame_due_for_display(&deadline, 90000, 0, 0, 0));
    assert(deadline > 90000 && deadline < 90021);
    double low = 0, high = 0;
    assert(frame_due_for_display(&low, 1, 4096, 4096, 0));
    assert(frame_due_for_display(&high, 1, 20480, 4096, 0));
    assert(low < 1000.0 / PAL_HZ && high > 1000.0 / PAL_HZ);
    unsigned reserve = audio_reserve(240, 4096);
    assert(reserve == 42336 && !audio_reserve(16, 4096));
    assert(!frame_due_for_display(&deadline, 90240, 4096, 4096, reserve));
    deadline = 90240;
    assert(!frame_due_for_display(&deadline, 90241, 4096, 4096, reserve));
    assert(frame_due_for_display(&deadline, 90242, reserve + 8192, 4096, reserve));
}

int main(int argc, char **argv) {
    check_pacing();
    if (argc == 2 && !strcmp(argv[1], "--reload")) {
        int w, h;
        assert(!SDL_Init(SDL_INIT_VIDEO));
        settings_window_size(3, 0, &w, &h);
        assert(w > 0 && h > 0 && !strcmp(cfg("DB4A_WINDOW"), "3840x2160"));
        assert(!strcmp(cfg("DB4A_WIDE"), "1621") && !strcmp(cfg("DB4A_TALL"), "912"));
        assert(!cfg_bool("DB4A_FULLSCREEN", 1) && cfg_bool("DB4A_MUTE", 0));
        SDL_Quit();
        return 0;
    }
    const char *original = "# user settings\r\n  WIDE = 400  # camera\r\nmute = 1";
    FILE *f = fopen("db4a.conf", "wbx");
    assert(f);
    fputs(original, f);
    fclose(f);
    assert(!SDL_Init(SDL_INIT_VIDEO));
    SDL_Window *win = SDL_CreateWindow("test", 0, 0, 800, 450, SDL_WINDOW_RESIZABLE);
    assert(win);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    assert(ren && !SDL_RenderSetLogicalSize(ren, 400, 224));
    SDL_Texture *game =
        SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);
    assert(game);
    int w, h;
    /* At maximum magnification even a custom width must stay unchanged. */
    assert(!display_zoom(ren, 400, 225, 1));
    assert(fb_width == 400 && fb_height == 224);
    key(SDLK_LEFT);
    key(SDLK_ESCAPE);
    assert(settings_dialog(win, ren, game, 0));
    check_file(original);
    SDL_GetWindowSize(win, &w, &h);
    assert(w == 800 && h == 450 && !draws);

    /* Use the same menu coordinates from gameplay. Click the previous window
     * preset, move up to the last row, then zoom out one notch. */
    click(160, 44);
    key(SDLK_UP);
    key(SDLK_LEFT);
    click(256, 196);
    assert(settings_dialog(win, ren, game, 0));
    SDL_GetWindowSize(win, &w, &h);
    assert(w == 640 && h == 360);
    assert(fb_width == 446 && fb_height == 251 && draws == 1);
    SDL_RenderGetLogicalSize(ren, &w, &h);
    assert(w == 446 && h == 251);
    assert(!SDL_QueryTexture(game, NULL, NULL, &w, &h) && w == FB_W && h == FB_H);
    check_file("# user settings\r\n  WIDE = 446  # camera\r\nmute = 1\nwindow = 640x360\ntall = 251\n");
    settings_window_size(3, 0, &w, &h);
    assert(w == 640 && h == 360 && !strcmp(cfg("DB4A_TALL"), "251"));
    settings_window_size(2, 1, &w, &h);
    assert(w == 892 && h == 502);

    key(SDLK_UP);
    key(SDLK_RIGHT);
    key(SDLK_RETURN);
    assert(settings_dialog(win, ren, game, 1));
    assert(draws == 1 && fb_width == 446 && fb_height == 251);
    key(SDLK_F11);
    key(SDLK_RETURN);
    assert(settings_dialog(win, ren, game, 0));
    assert((SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) && cfg_bool("DB4A_FULLSCREEN", 0));
    key(SDLK_F11);
    key(SDLK_RETURN);
    assert(settings_dialog(win, ren, game, 0));
    assert(!(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) && !cfg_bool("DB4A_FULLSCREEN", 1));
    SDL_GetWindowSize(win, &w, &h);
    assert(w == 640 && h == 360);
    key(SDLK_LEFT);
    key(SDLK_F9);
    assert(settings_dialog(win, ren, game, 0));
    SDL_GetWindowSize(win, &w, &h);
    assert(w == 640 && h == 360);
    SDL_Event quit;
    SDL_zero(quit);
    quit.type = SDL_QUIT;
    assert(SDL_PushEvent(&quit) == 1);
    assert(!settings_dialog(win, ren, game, 0));
    check_hud(win, ren, game);
    SDL_DestroyTexture(game);
    check_4k(win, ren);
    display_close_hud();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    puts("Settings dialog, wheel zoom, window, fullscreen and config checks passed");
    return 0;
}
