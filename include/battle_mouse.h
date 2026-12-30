#ifndef DB4A_BATTLE_MOUSE_H
#define DB4A_BATTLE_MOUSE_H

#include <SDL2/SDL.h>

int battle_mouse_event(SDL_Renderer *ren, const SDL_Event *event, unsigned frame);
void battle_mouse_cancel(void);
void battle_mouse_draw(SDL_Renderer *ren);

#endif
