#ifndef DB4A_MENU_MOUSE_H
#define DB4A_MENU_MOUSE_H
#include <SDL2/SDL.h>

int skirmish_dialog(SDL_Renderer *ren, unsigned frame);
int menu_escape(unsigned frame);
int menu_mouse_event(SDL_Renderer *ren, const SDL_Event *event, unsigned frame, int *dialog);
void menu_mouse_cursor(int want_hand);
int menu_mouse_hover(SDL_Renderer *ren, int wx, int wy, int x, int y);
void menu_mouse_cancel(void);
void menu_mouse_saved(void);
void menu_mouse_paint(void);
void menu_mouse_close(void);
#endif
