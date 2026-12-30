#ifndef DB4A_SETTINGS_H
#define DB4A_SETTINGS_H

#include <SDL2/SDL.h>

/* Logical map height at 100% zoom. */
#define MAP_HEIGHT_100 336

/* Resolve the startup window size after the game view has been selected.
 * An explicit scale on the command line takes priority over the saved size. */
void settings_window_size(int scale, int explicit_scale, int *w, int *h);
int settings_is_fullscreen(SDL_Window *win);
int settings_fullscreen(SDL_Window *win, int on);

/* Present the native menu area or the entire battlefield. SDL uses the
 * same logical space for the event queue and window-to-pointer conversion. */
int display_init_hud(SDL_Renderer *ren);
void display_close_hud(void);
int display_menu_viewport(SDL_Renderer *ren);
void display_game(SDL_Renderer *ren, SDL_Texture *game);
int display_pointer(SDL_Renderer *ren, int wx, int wy, int *px, int *py);
SDL_Rect display_sidebar(int w, int h);
SDL_Rect display_roster(int w, int h);

/* The streaming texture is allocated once at FB_W by FB_H. */
void display_upload(SDL_Texture *game);
void display_frame(SDL_Renderer *ren, SDL_Texture *game);
double wheel_steps(const SDL_MouseWheelEvent *wheel);
int display_zoom(SDL_Renderer *ren, int wx, int wy, double steps);
void display_fit_map(SDL_Renderer *ren);

/* Modal display screen. Returns zero only for a window close request.
 * The caller owns the gameplay clock, queued audio and held pad buttons. */
int settings_dialog(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *game, int fixed_view);
/* Frontend menu for scenes without a live Options screen. */
int pause_dialog(SDL_Renderer *ren);

#endif
