/* Start-up notice. See include/splash.h. */
#include "pixel_font.h"
#include "splash.h"
#include "render.h"
#include "config.h"
#include <string.h>
#include <stdlib.h>

static void put(int x, int y, const unsigned char rgb[3]) {
    if (x < 0 || y < 0 || x >= fb_width || y >= fb_height) return;
    memcpy(FB[y][x], rgb, 3);
}

static int text_w(const char *s, int scale) {
    return (int)strlen(s) * (GLYPH_W + 1) * scale;
}

static void text(int x, int y, const char *s, int scale, const unsigned char rgb[3]) {
    for (; *s; s++) {
        const unsigned char *g = glyph(*s);
        for (int r = 0; r < GLYPH_H; r++)
            for (int c = 0; c < GLYPH_W; c++)
                if (g[r] & (1 << (GLYPH_W - 1 - c)))
                    for (int sy = 0; sy < scale; sy++)
                        for (int sx = 0; sx < scale; sx++)
                            put(x + c * scale + sx, y + r * scale + sy, rgb);
        x += (GLYPH_W + 1) * scale;
    }
}

/* Centred on the LIVE width, not the allocation.
 *
 * This used to divide FB_W, the buffer's width, which is not the width anyone
 * is looking at: at the default 320 the notice sat 96 pixels right of centre,
 * and raising the allocation to hold a 1024-wide view would have pushed it off
 * the screen entirely. put() clips, so the fault was quiet -- it looked like a
 * layout choice rather than a bug. */
static void centred(int y, const char *s, int scale, const unsigned char rgb[3]) {
    text((fb_width - text_w(s, scale)) / 2, y, s, scale, rgb);
}

/* Deliberately plain. This is a notice, not a title card: it states what the
 * build is, who owns the game, and where the source lives. It does not borrow
 * anyone's logo, typeface or presentation. */
static const char *BODY[] = {
    "UNOFFICIAL NATIVE PORT",
    "NOT A SEGA RELEASE, AND NOT AFFILIATED",
    "WITH OR ENDORSED BY THE RIGHTS HOLDERS",
    "",
    "DUNE: THE BATTLE FOR ARRAKIS IS",
    "(C) VIRGIN INTERACTIVE AND WESTWOOD STUDIOS",
    "",
    "ORIGINAL GAME DATA INCLUDED",
    "",
    "GITHUB.COM/VEGASQ/DB4A",
};

void splash_draw(unsigned frame) {
    static const unsigned char BG[3]    = {  8,  10,  24 };
    static const unsigned char TITLE[3] = {236, 196,  92 };
    static const unsigned char WARN[3]  = {228, 120,  96 };
    static const unsigned char DIM[3]   = {168, 176, 200 };
    static const unsigned char LINK[3]  = {130, 200, 170 };

    for (int y = 0; y < fb_height; y++)
        for (int x = 0; x < fb_width; x++)
            put(x, y, BG);

    centred(28, "DB4A", 5, TITLE);

    int y = 74;
    for (unsigned i = 0; i < sizeof BODY / sizeof BODY[0]; i++, y += 11) {
        if (!*BODY[i]) continue;
        const unsigned char *col = DIM;
        if (i == 1 || i == 2) col = WARN;
        if (i == 9)           col = LINK;
        centred(y, BODY[i], 1, col);
    }

    /* Blink, so it reads as "waiting for you" rather than "stuck". */
    if ((frame / 25) & 1)
        centred(224 - 24, "CLICK OR PRESS ANY KEY", 1, DIM);
}

int splash_frames(void) {
    const char *s = cfg("DB4A_SPLASH");
    if (s) { int n = atoi(s); return n < 0 ? 0 : n; }
    return 200;                     /* about four seconds at 49.7 Hz */
}
