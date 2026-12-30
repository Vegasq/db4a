#ifndef RENDER_H
#define RENDER_H
#include <stdint.h>
#include <stdio.h>
/* FB_W and FB_H are the ALLOCATION size. The live size is fb_width x
   fb_height, which is 320x224 unless widescreen is enabled -- see
   docs/widescreen.md. Keeping the buffer at its maximum means one binary
   serves every size and the choice is a runtime one.
   Compact maps span 32 cells. Large maps have a one-cell border on
   each side of the 64-cell grid, leaving 62 playable cells. At 32 pixels
   per cell a 16:9 view can therefore show 1820x1024 real map pixels. */
#define FB_W (62 * 32)
#define FB_H 1024
extern uint8_t FB[FB_H][FB_W][3];
extern int fb_width;      /* live width,  <= FB_W */
extern int fb_height;     /* live height, <= FB_H */

/* Optional SDL layer in the original screen coordinates. With no target
 * the reference renderer still composites all sprites directly into FB. */
/* The unused upper-left area holds up to 102 unit gauges, eight per row.
 * Their anchors are in map pixels, their artwork is in HUD pixels. */
enum { GAUGE_W = 14, GAUGE_H = 6, GAUGE_COLS = 8, GAUGE_COUNT = 102 };
/* Reserved below the gauges and warning, left of the sidebar. */
enum { ROSTER_TOP = 128 };
struct hud_gauge {
    int x, top, h, u, v;
};
struct hud_layer {
    uint8_t rgba[224][320][4];
    int visible, warning;
    double map_pixels_per_hud;
    unsigned count;
    struct hud_gauge gauges[GAUGE_COUNT];
    int roster_w, roster_h;
    unsigned roster_hover; /* unit ID plus one, zero outside the grid */
};
extern struct hud_layer *render_hud;
void render_hud_icon(unsigned icon, int x, int y);
int render_world_offset(void);
int render_widescreen_gameplay(void);
void render_wide_stats(unsigned long *guard, unsigned long *ext, int *hsa, int *hsb);
/* Scroll state is latched per scanline while the frame executes, because the
   game changes vertical scroll mid-frame and a real VDP uses the value in
   effect at each line. Call render_line_latch(line) at the START of each
   scanline; render_frame() then draws from the latched values, not live
   registers. render_frame_begin() resets the latch for a new frame. */
void render_frame_begin(void);
void render_line_latch(unsigned line);
/* Maintain the map and VRAM even when SDL skips a late picture. */
void render_prepare(void);
void render_frame(void);
void render_sprites(void);
int  render_write_ppm(const char *path);
#endif
