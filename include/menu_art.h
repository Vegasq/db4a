#ifndef DB4A_MENU_ART_H
#define DB4A_MENU_ART_H
#include <stdint.h>
#include <string.h>

/* Generated from the menu scenes, dialog patterns and selection sprite. */
extern const unsigned menu_palette[64];
extern const uint8_t menu_font[128][64], menu_selector[16][16];
extern const uint8_t menu_desert[96][320], menu_options_footer[8][168];

#define MENU_WHITE menu_palette[8]
#define MENU_CYAN menu_palette[13]
#define MENU_BLACK menu_palette[9]
#define MENU_GREY 0xaaaaaa

typedef void (*menu_plot)(int x, int y, unsigned rgb);

static inline void menu_text(menu_plot plot, int x, int y, const char *text, unsigned ink) {
    for (; *text; text++, x += 8) {
        const uint8_t *tile = menu_font[(unsigned char)*text & 127];
        for (int i = 0; i < 64; i++)
            if (tile[i] == 8 || tile[i] == 15)
                plot(x + i % 8, y + i / 8, tile[i] == 8 ? ink : MENU_BLACK);
    }
}

static inline void menu_center(menu_plot plot, int x, int y, const char *text, unsigned ink) {
    menu_text(plot, x - 4 * (int)strlen(text), y, text, ink);
}

static inline void menu_arrow(menu_plot pixel, int x, int y) {
    static const unsigned silver[16] = {[8] = MENU_GREY, [9] = 0xeeeeee,
                                        [10] = MENU_GREY, [11] = 0x888888};
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            int shade = menu_selector[j][i];
            if (shade) pixel(x + i, y + j, silver[shade]);
        }
}

static inline void menu_background(uint32_t pixels[224][320]) {
    for (int y = 0; y < 224; y++)
        for (int x = 0; x < 320; x++)
            pixels[y][x] = menu_palette[y < 128 ? menu_desert[0][0] : menu_desert[y - 128][x]];
}

#endif
