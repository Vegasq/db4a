#ifndef DB4A_SAVE_MENU_H
#define DB4A_SAVE_MENU_H

#include <SDL2/SDL.h>
#include <stdint.h>

enum save_result { SAVE_QUIT, SAVE_BACK, SAVE_LOADED, SAVE_RESUME_MISSION };
const char *quick_path(void);
enum save_result save_dialog(SDL_Renderer *ren, int saving, int mission_menu,
                             int recording, uint32_t *pc, unsigned *frames);

#endif
