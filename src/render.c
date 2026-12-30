/* Software renderer for the VDP's scroll planes and sprites.
 *
 * Output is a 320x224 RGB framebuffer. This is deliberately a whole-frame
 * renderer rather than per-scanline: this ROM has no HBlank handler, so no
 * mid-frame register changes need to be honoured, and a frame renderer is far
 * easier to verify against a reference.
 */
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "vdp.h"
#include "render.h"
#include "hal.h"
#include "widescreen.h"
#include "mapview.h"
#include "objects.h"
#include "config.h"
#include "m68k.h"
#include "mouse.h"
#include <string.h>

uint8_t FB[FB_H][FB_W][3];
int fb_width = 320;
int fb_height = 224;
struct hud_layer *render_hud;

/* Set by the plane pass: 1 where the visible plane pixel came from a
 * high-priority pattern. Read by the sprite pass, which is why it is file
 * scope rather than a local. */
static uint8_t plane_hi[FB_H][FB_W];
/* Was ANY plane pixel drawn here, at any priority? Distinct from plane_hi:
   that asks whether the pixel wins over a low sprite, this asks whether the
   ground is drawn at all. Unexplored map is backdrop, so a false here means
   the player cannot see this square -- which is what the widened strip needs
   in order not to show units standing in the fog. */
static uint8_t plane_any[FB_H][FB_W];

/* Sprite pixels a high-priority plane pattern hid. Zero means the priority
 * rule made no difference, which is the only honest way to tell whether a
 * frame exercises it at all -- DB4A_LOG_OCCLUDE reports it.
 *
 * Note the headless build only renders when a screenshot is requested, so
 * these counters stay at zero on a run with no DB4A_SHOTS. That is not the
 * same as "the rule never fires", and reading it that way cost a wrong
 * conclusion here twice. */
unsigned long render_occluded;
unsigned long render_planehi;   /* high-priority plane pixels drawn */

/* 9-bit BGR -> 8-bit RGB.
 *
 * A 3-bit component does NOT map linearly onto 0-255. The VDP shares one DAC
 * range across shadow, normal and highlight modes, so normal mode occupies
 * only the middle of the range: the component behaves as a 4-bit value of
 * (c << 1) out of 15, and highlight adds 7 on top to reach full scale.
 * Full intensity in normal mode is therefore 14/15 = 238, not 255.
 *
 * Using a naive c*255/7 ramp made every non-black pixel disagree with the
 * reference emulator while the image structure matched exactly.
 */
#define LVL(n)  ((uint8_t)(((n) * 255 + 7) / 15))

__attribute__((unused)) static const uint8_t LVL_SHADOW[8]    = { LVL(0), LVL(1), LVL(2),  LVL(3),
                                          LVL(4), LVL(5), LVL(6),  LVL(7)  };
static const uint8_t LVL_NORMAL[8]    = { LVL(0), LVL(2), LVL(4),  LVL(6),
                                          LVL(8), LVL(10),LVL(12), LVL(14) };
__attribute__((unused)) static const uint8_t LVL_HIGHLIGHT[8] = { LVL(7), LVL(8), LVL(9),  LVL(10),
                                          LVL(11),LVL(12),LVL(13), LVL(15) };

static void cram_rgb_mode(uint16_t c, uint8_t out[3], const uint8_t lvl[8]) {
    out[0] = lvl[(c >> 1) & 7];
    out[1] = lvl[(c >> 5) & 7];
    out[2] = lvl[(c >> 9) & 7];
}
static void cram_rgb(uint16_t c, uint8_t out[3]) {
    cram_rgb_mode(c, out, LVL_NORMAL);
}

/* Same 4x3 column-major tiles and live palette as the lead portrait
 * at $98DC. Read the sheet directly without replacing the VRAM slot. */
void render_hud_icon(unsigned icon, int x, int y) {
    if (!render_hud || icon < 64 || icon > 106 || (unsigned)x > 288 || (unsigned)y > 200) return;
    uint32_t entry = 0x60e84 + 8 * icon;
    uint32_t src = m68k_read32(entry);
    unsigned palette = m68k_read8(entry + 4) == 0xfe ? 16 : 48;
    for (int col = 0; col < 4; col++)
        for (int row = 0; row < 24; row++)
            for (int pair = 0; pair < 4; pair++) {
                unsigned byte = m68k_read8(src++);
                for (int i = 0; i < 2; i++) {
                    unsigned c = i ? byte & 15 : byte >> 4;
                    if (!c) continue;
                    uint8_t *p = render_hud->rgba[y + row][x + col * 8 + pair * 2 + i];
                    cram_rgb(VDP.cram[palette + c], p);
                    p[3] = 255;
                }
            }
}

/* 4bpp 8x8 tile: 32 bytes, one nibble per pixel, high nibble leftmost. */
static uint8_t tile_pixel(unsigned tile, unsigned x, unsigned y) {
    uint32_t base = tile * 32u + y * 4u + (x >> 1);
    uint8_t b = VDP.vram[base & 0xFFFF];
    return (x & 1) ? (b & 0x0F) : (b >> 4);
}

/* The window is a third tilemap layer that REPLACES plane A over a
 * rectangular region, and does not scroll. Its extent comes from two
 * registers:
 *
 *   reg17  bits 0-4 = horizontal position in 2-cell units, bit 7 = RIGT
 *          RIGT=0 -> window spans columns [0, pos*2)
 *          RIGT=1 -> window spans columns [pos*2, right edge)
 *   reg18  bits 0-4 = vertical position in cell units, bit 7 = DOWN
 *          DOWN=0 -> window spans rows [0, pos)
 *          DOWN=1 -> window spans rows [pos, bottom)
 *
 * Its nametable rows are always 64 entries wide in H40 and 32 in H32,
 * independent of the plane-size register.
 *
 * Missing this made the house-select screen render as a handful of stray
 * tiles: the game had drawn the entire screen to the window, so plane A was
 * legitimately almost empty and nothing was wrong except that we never looked
 * at the layer holding the picture.
 */
static int window_covers(int cx, int cy) {
    unsigned r17 = VDP.reg[17], r18 = VDP.reg[18];
    unsigned hpos = (r17 & 0x1F) * 2;
    unsigned vpos = (r18 & 0x1F);
    int in_h = (r17 & 0x80) ? (cx >= (int)hpos) : (cx < (int)hpos);
    int in_v = (r18 & 0x80) ? (cy >= (int)vpos) : (cy < (int)vpos);
    return in_h && in_v;
}

static unsigned sample_window(int px, int py, int *prio) {
    uint32_t base = (uint32_t)(VDP.reg[3] & 0x3E) << 10;
    unsigned pitch = vdp_h40() ? 64u : 32u;
    unsigned tx = (unsigned)px >> 3, ty = (unsigned)py >> 3;
    uint32_t e = base + (ty * pitch + tx) * 2u;
    uint16_t ent = (uint16_t)((VDP.vram[e & 0xFFFF] << 8) | VDP.vram[(e + 1) & 0xFFFF]);

    unsigned tile = ent & 0x7FF;
    unsigned fx = (ent >> 11) & 1, fy = (ent >> 12) & 1;
    unsigned pal = (ent >> 13) & 3;
    *prio = (ent >> 15) & 1;

    unsigned ix = (unsigned)px & 7, iy = (unsigned)py & 7;
    if (fx) ix = 7 - ix;
    if (fy) iy = 7 - iy;
    unsigned c = tile_pixel(tile, ix, iy);
    return c ? (pal * 16 + c) : 0;
}

static unsigned plane_w(void) {
    switch (VDP.reg[16] & 3) { case 0: return 32; case 1: return 64; default: return 128; }
}
static unsigned plane_h(void) {
    switch ((VDP.reg[16] >> 4) & 3) { case 0: return 32; case 1: return 64; default: return 128; }
}

static unsigned sample_tile(uint16_t ent, int px, int py, int *prio) {
    unsigned tile = ent & 0x7FF;
    unsigned fx = (ent >> 11) & 1, fy = (ent >> 12) & 1;
    unsigned pal = (ent >> 13) & 3;
    *prio = (ent >> 15) & 1;

    unsigned ix = (unsigned)px & 7, iy = (unsigned)py & 7;
    if (fx) ix = 7 - ix;
    if (fy) iy = 7 - iy;
    unsigned c = tile_pixel(tile, ix, iy);
    return c ? (pal * 16 + c) : 0;
}

/* Returns colour index 0-63, or 0 for transparent. */
static unsigned sample_plane(uint32_t nt_base, int px, int py, int *prio) {
    unsigned pw = plane_w(), ph = plane_h();
    unsigned tx = ((unsigned)px >> 3) % pw;
    unsigned ty = ((unsigned)py >> 3) % ph;
    uint32_t e = nt_base + (ty * pw + tx) * 2u;
    uint16_t ent = (uint16_t)((VDP.vram[e & 0xFFFF] << 8) | VDP.vram[(e + 1) & 0xFFFF]);

    return sample_tile(ent, px, py, prio);
}

static int16_t hscroll_for(unsigned line, int plane_b) {
    uint32_t base = (uint32_t)(VDP.reg[13] & 0x3F) << 10;
    unsigned mode = VDP.reg[11] & 3;
    unsigned row = (mode == 0) ? 0 : (mode == 2) ? (line & ~7u) : line;
    uint32_t a = base + row * 4u + (plane_b ? 2u : 0u);
    return (int16_t)((VDP.vram[a & 0xFFFF] << 8) | VDP.vram[(a + 1) & 0xFFFF]);
}

static int16_t vscroll_for(unsigned col, int plane_b) {
    unsigned mode = (VDP.reg[11] >> 2) & 1;   /* 0 = whole screen, 1 = per 2 cells */
    unsigned idx = mode ? ((col >> 4) * 2u) : 0u;
    idx += plane_b ? 1u : 0u;
    return (int16_t)VDP.vsram[idx % VSRAM_SIZE];
}

/* One entry per visible scanline. hscroll is stored already resolved, since
   its table lives in VRAM and that VRAM can be overwritten later in the frame;
   vsram is copied wholesale because per-2-cell mode indexes up to 40 entries.
   reg11 comes along so the scroll MODE is read as it was at that line too. */
static struct {
    int16_t  hs_a, hs_b;
    uint16_t vsram[VSRAM_SIZE];
    uint8_t  reg11;
} LATCH[FB_H];
static unsigned latched;          /* how many lines this frame have been latched */

void render_frame_begin(void) { latched = 0; }

void render_line_latch(unsigned line) {
    if (line >= FB_H) return;
    LATCH[line].hs_a  = hscroll_for(line, 0);
    LATCH[line].hs_b  = hscroll_for(line, 1);
    LATCH[line].reg11 = VDP.reg[11];
    memcpy(LATCH[line].vsram, VDP.vsram, sizeof LATCH[line].vsram);
    if (line + 1 > latched) latched = line + 1;
}

/* vscroll for a column, out of a latched line rather than live VSRAM. */
static int16_t vscroll_latched(unsigned line, unsigned col, int plane_b) {
    unsigned mode = (LATCH[line].reg11 >> 2) & 1;
    unsigned idx = mode ? ((col >> 4) * 2u) : 0u;
    idx += plane_b ? 1u : 0u;
    return (int16_t)LATCH[line].vsram[idx % VSRAM_SIZE];
}

/* Widescreen anchoring.
 *
 * In GAMEPLAY extra space opens on the left. The reference image keeps all
 * sprites in the original 320 columns. SDL draws the HUD separately so that
 * map magnification cannot change the size of the interface.
 *
 * MENUS are 320-wide compositions with nothing to anchor. Shifting them right
 * just leaves them lopsided, so they are centred and the surplus is left as
 * pillarbox, which reads as deliberate rather than broken. */
/* Which scene are we in?
 *
 * The game's main loop dispatches through a function pointer at $FFFFE002, so
 * that pointer IS the scene identifier -- far more reliable than inferring the
 * scene from what happens to be on screen. Observed across a full playthrough
 * and all three houses:
 *
 *     006D0C  gameplay                 017C32  publisher logos
 *     00608E  gameplay, placing a building   024724  mentat / world map
 *     00B540  gameplay                 024812  house select
 *     000000  cutscenes and transitions      004500  transitions
 *
 * All three houses use 006D0C, so this is not Atreides-specific.
 *
 * DB4A_WIDE_SCENES overrides the gameplay set as comma-separated hex, for a
 * mission or a house that turns out to use a handler not listed here. */
static uint32_t scene_id(void) {
    size_t rl;
    const uint8_t *r = hal_ram_ptr(&rl);
    if (!r || rl < 0x10000) return 0;
    return ((uint32_t)r[0xE002] << 24) | ((uint32_t)r[0xE003] << 16)
         | ((uint32_t)r[0xE004] << 8)  |  (uint32_t)r[0xE005];
}

static int scene_is_gameplay(void) {
    static uint32_t list[16];
    static int n = -1;
    if (n < 0) {
        const char *e = getenv("DB4A_WIDE_SCENES");
        n = 0;
        if (e) {
            char buf[128];
            snprintf(buf, sizeof buf, "%s", e);
            for (char *t = strtok(buf, ","); t && n < 16; t = strtok(NULL, ","))
                list[n++] = (uint32_t)strtoul(t, NULL, 16);
        }
        if (!n) { list[0] = 0x006D0Cu; list[1] = 0x00608Eu; list[2] = 0x00B540u; n = 3; }
    }
    uint32_t s = scene_id();
    for (int i = 0; i < n; i++) if (s == list[i]) return 1;
    return 0;
}

unsigned long wide_guard_px, wide_ext_px, render_fogged;   /* DB4A_LOG_WIDE diagnostic */

/* Renderer-side counters for one frame, read and reset by the caller, which
   is the only place that knows the real frame number. Reporting from inside
   render_frame() instead would number the frames by how many times it has
   been CALLED -- and headless does not call it every frame, so the two drift
   apart and every correlation against input is quietly shifted. */
void render_wide_stats(unsigned long *guard, unsigned long *ext,
                       int *hsa, int *hsb) {
    int mid = fb_height / 2;
    int have = ((unsigned)mid < latched);
    *guard = wide_guard_px; *ext = wide_ext_px;
    *hsa = have ? LATCH[mid].hs_a : hscroll_for((unsigned)mid, 0);
    *hsb = have ? LATCH[mid].hs_b : hscroll_for((unsigned)mid, 1);
    wide_guard_px = 0; wide_ext_px = 0;
}

/* True when the view is larger than the cartridge's own 320x224 in EITHER
   direction and we are in gameplay. Checking width alone left a 320x240 view
   with its extra lines drawn but no units in them, because everything that
   fills the margins hangs off this one predicate. */
int render_widescreen_gameplay(void) {
    return (fb_width > 320 || fb_height > 224) && scene_is_gameplay();
}

int render_world_offset(void) {
    int extra = fb_width - 320;
    if (extra <= 0) return 0;
    return render_widescreen_gameplay() ? extra : extra / 2;
}

/* The map repeats the same tile pairs across thousands of cells. Both
 * planes use the same world grid, so compose each distinct eight-pixel
 * row once, including the masks used for sprite priority and fog. */
struct map_row {
    uint32_t pair;
    uint8_t line, rgb[8][3], hi[8], any[8], high_count, lit_count;
};
static struct map_row rows[4096];

static unsigned plane_color(unsigned ca, unsigned cb, int pa, int pb, uint8_t *hi) {
    *hi = (pa && ca) || (pb && cb);
    if (pa && ca) return ca;
    if (pb && cb) return cb;
    return ca ? ca : cb;
}

static const struct map_row *map_row(uint16_t a, uint16_t b, unsigned line,
                                     const uint8_t backdrop[3]) {
    uint32_t pair = ((uint32_t)a << 16) | b;
    unsigned slot = ((pair * 2654435761u) >> 20) ^ line;
    struct map_row *r = &rows[slot];
    if (r->pair == pair && r->line == line) return r;
    r->pair = pair;
    r->line = line;
    r->high_count = r->lit_count = 0;
    for (int i = 0; i < 8; i++) {
        int pa, pb;
        unsigned ca = sample_tile(a, i, line, &pa);
        unsigned cb = sample_tile(b, i, line, &pb);
        unsigned pick = plane_color(ca, cb, pa, pb, &r->hi[i]);
        r->any[i] = pick != 0;
        if (pick) cram_rgb(VDP.cram[pick], r->rgb[i]);
        else memcpy(r->rgb[i], backdrop, 3);
        r->high_count += r->hi[i];
        r->lit_count += (r->rgb[i][0] | r->rgb[i][1] | r->rgb[i][2]) != 0;
    }
    return r;
}

static void draw_map_line(int y, int end, int offset, int left, int wy,
                          uint16_t tiles[2][FB_W/8+1], const uint8_t backdrop[3]) {
    for (int x = 0; x < end;) {
        int tx = (x + (left & 7)) / 8, first = (left + x) & 7;
        const struct map_row *r = map_row(tiles[0][tx], tiles[1][tx], wy & 7, backdrop);
        if (!first && x + 8 <= end && (x >= offset || x + 8 <= offset)) {
            memcpy(&FB[y][x], r->rgb, sizeof r->rgb);
            memcpy(&plane_hi[y][x], r->hi, 8);
            memcpy(&plane_any[y][x], r->any, 8);
            render_planehi += r->high_count;
            if (x < offset) wide_ext_px += r->lit_count;
            x += 8;
        } else {
            for (int i = first; i < 8 && x < end; i++, x++) {
                memcpy(FB[y][x], r->rgb[i], 3);
                plane_hi[y][x] = r->hi[i];
                plane_any[y][x] = r->any[i];
                render_planehi += r->hi[i];
                if (x < offset && (r->rgb[i][0] | r->rgb[i][1] | r->rgb[i][2])) wide_ext_px++;
            }
        }
    }
}

void render_prepare(void) {
    mapview_poll();
    mapview_check();
    widescreen_extend();
}

void render_frame(void) {
    if (render_hud) {
        render_hud->visible = render_hud->warning = 0;
        render_hud->roster_w = render_hud->roster_h = 0;
        render_hud->roster_hover = 0;
        render_hud->count = 0;
        memset(render_hud->rgba, 0, sizeof render_hud->rgba);
    }
    render_prepare();
    uint32_t nt_a = (uint32_t)(VDP.reg[2] & 0x38) << 10;
    uint32_t nt_b = (uint32_t)(VDP.reg[4] & 0x07) << 13;
    uint8_t backdrop[3];
    cram_rgb(VDP.cram[VDP.reg[7] & 0x3F], backdrop);

    if (!vdp_display_enabled()) {
        for (int y = 0; y < fb_height; y++)
            for (int x = 0; x < fb_width; x++)
                memset(FB[y][x], 0, 3);
        return;
    }

    /* The margin: everything outside the 320x224 the cartridge maintains. */
    int wide = render_widescreen_gameplay();
    int offset = render_world_offset();
    int strip_left = wide ? offset : 0;
    int strip_bot = wide ? 224 : fb_height;
    /* The hardware tile rings update one edge per scroll step. Moving
       the camera to fit a large viewport can skip a whole ring, leaving
       the previous base duplicated under the HUD. In mouse mode draw the
       entire battlefield from the same cells. Keep the original planes
       for menus, cutscenes and the reference renderer. */
    int whole_map = mouse_steering_active() && mapview_ready();
    int mapped = mapview_ready();
    /* VRAM and palette entries may change between frames. No valid line
     * has index 255, even when both entries are 0xffff. */
    if (mapped && wide) memset(rows, 0xff, sizeof rows);
    uint16_t tiles[2][FB_W/8+1];
    int cam_px = (int)(int16_t)m68k_read16(0x00FFE3BEu);
    int cam_py = (int)(int16_t)m68k_read16(0x00FFE3C0u);

    for (int y = 0; y < fb_height; y++) {
        /* Fall back to live state for any line that was never latched -- a
           frame rendered outside the normal loop, or before the first latch. */
        int have = ((unsigned)y < latched);
        int16_t hs_a = have ? LATCH[y].hs_a : hscroll_for((unsigned)y, 0);
        int16_t hs_b = have ? LATCH[y].hs_b : hscroll_for((unsigned)y, 1);
        int pillar = wide ? 0 : offset;
        int wy = cam_py + y, left = cam_px - offset;
        if (mapped && (wide || whole_map) && (y == 0 || !(wy & 7))) {
            int cols = (fb_width + (left & 7) + 7) / 8;
            for (int i = 0; i < cols; i++) {
                tiles[0][i] = mapview_entry(0, (left >> 3) + i, wy >> 3);
                tiles[1][i] = mapview_entry(1, (left >> 3) + i, wy >> 3);
            }
        }
        if (!wide && y >= 224) {
            memset(FB[y], 0, fb_width * 3);
            continue;
        }
        /* In mouse mode both planes come from the map. With the original
         * controls only the margins do. Leave the VDP window and scrolling
         * rules below intact for the rest of the scanline. */
        int map_end = 0;
        if (wide && mapped) {
            map_end = whole_map || y >= strip_bot ? fb_width : strip_left;
            draw_map_line(y, map_end, offset, left, wy, tiles, backdrop);
        }
        for (int x = map_end; x < fb_width; x++) {
            if (!wide && (x < pillar || x >= pillar + 320)) {
                memset(FB[y][x], 0, 3);      /* bars, not stretched content */
                /* plane_hi persists between frames, and which columns are bars
                   moves as the view changes. Leaving a stale 1 here would make
                   the sprite pass believe a high-priority plane pixel covers
                   this column and silently drop low-priority sprites over it. */
                plane_hi[y][x] = 0;
                plane_any[y][x] = 0;
                continue;
            }
            int16_t vs_a = have ? vscroll_latched((unsigned)y, (unsigned)(x - offset), 0)
                                : vscroll_for((unsigned)x, 0);
            int16_t vs_b = have ? vscroll_latched((unsigned)y, (unsigned)(x - offset), 1)
                                : vscroll_for((unsigned)x, 1);
            int pa, pb;
            unsigned ca, cb;
            /* Inside the window region the window replaces plane A entirely,
               and is not scrolled. */
            int wx = x - offset;

            /* MEASURED INERT, 2026-08-23 -- kept, but do not trust the
               reasoning below without re-measuring.
               .
               This was added to stop a stray lump of terrain at the map's
               western edge, on the theory that the extension wraps around the
               512-pixel plane and comes back on the map's far side. The
               condition it actually tests is whether the extension straddles
               plane column 0, which is the ring's ORIGIN, not the map's edge:
               it fires whenever (hscroll mod 512) <= 80, at 245 frames of the
               wide.txt recording, at hscroll values scattered across the run.
               .
               And it changes nothing. Rendering the 32 frames where it is
               most active with and without it (DB4A_WIDE_NOGUARD=1) gives
               byte-identical output, 32/32 -- including the map's west edge,
               where hscroll pins at 512 and it blanks all 17920 extension
               pixels. Every pixel it paints was already backdrop.
               .
               So it is not the cause of the black bar at the left edge; the
               game's own tilemap holds black there. See docs/widescreen.md.
               .
               THAT LAST LINE STOPPED BEING TRUE. It was measured when the
               margin came from the tilemap, which held black there anyway --
               "every pixel it paints was already backdrop". The margin now
               comes from the game's MAP, so the pixels it paints are real
               map, and this guard erases them before the map path below ever
               runs. It paints exactly offset - (hscroll mod
               512) pixels, which is a black bar at the left edge that grows
               and shrinks as you scroll -- reported from play, reproduced
               from a save state at CAM_X=1493, nowhere near a camera limit,
               over map cells the game had already explored:
               .
                   guard on   black bar 39 px      (margin 80, hscroll 41)
                   guard off  black bar  0 px
               .
               and 39 = 80 - 41 held at every view width tried, 400 through
               640, which is what identified it.
               .
               So it now applies only where it was measured inert: the
               fallback path, before mapview has learned the map base. There
               the tilemap really can wrap its 512-pixel plane. The map path
               cannot -- it is indexed by absolute world position, with no
               ring to wrap around. */
            static int noguard = -1;
            if (noguard < 0) noguard = getenv("DB4A_WIDE_NOGUARD") ? 1 : 0;
            if (!noguard && !mapped && x < offset) {
                int hs = ((hs_b % 512) + 512) % 512;
                if (x - offset + hs < 0) {
                    memcpy(FB[y][x], backdrop, 3);
                    plane_hi[y][x] = 0;      /* backdrop, not a plane pixel */
                    plane_any[y][x] = 0;
                    wide_guard_px++;
                    continue;
                }
            }
            /* In the MARGIN, read the game's map rather than the tilemap.
             *
             * The cartridge only fills the tilemap for the 320 pixels it
             * believes are visible, so outside that the tilemap holds whatever
             * was last there. The map does not have that problem: it is the
             * game's own record of the world, indexed by absolute position, so
             * a margin pixel is looked up exactly like any other -- no ring, no
             * lap, no dependence on which way the camera last moved.
             *
             * Screen and world differ by exactly the camera, because the
             * cartridge's horizontal scroll IS the negated camera. */
            if (whole_map) {
                int tx = (x + (left & 7)) / 8;
                ca = sample_tile(tiles[0][tx], left + x, wy, &pa);
                cb = sample_tile(tiles[1][tx], left + x, wy, &pb);
            } else if (window_covers(wx >> 3, y >> 3)) {
                ca = sample_window(wx, y, &pa);
                cb = sample_plane(nt_b, wx - hs_b, y + vs_b, &pb);
            } else {
                ca = sample_plane(nt_a, wx - hs_a, y + vs_a, &pa);
                cb = sample_plane(nt_b, wx - hs_b, y + vs_b, &pb);
            }

            uint8_t hi;
            unsigned pick = plane_color(ca, cb, pa, pb, &hi);

            /* Remembered for the sprite pass: a LOW-priority sprite is drawn
               behind a high-priority plane pixel. This is what puts units
               under the fog of war. */
            plane_hi[y][x] = (uint8_t)hi;
            plane_any[y][x] = pick ? 1 : 0;
            if (hi) render_planehi++;

            if (pick) cram_rgb(VDP.cram[pick & 0x3F], FB[y][x]);
            else      memcpy(FB[y][x], backdrop, 3);
            /* Count extension pixels that actually SHOW something. A non-zero
               pick is not enough: the columns west of the view are filled with
               tiles whose colour is black, so they read as content while
               looking like a blank bar. */
            if (x < offset &&
                (FB[y][x][0] | FB[y][x][1] | FB[y][x][2])) wide_ext_px++;
        }
    }
    render_sprites();
}

/* A 12-pixel gauge with a dark keyline. Reserve the rightmost 80
 * pixels for the sidebar. Leave the cursor, other units and fog intact. */
static void draw_unit_bars(const struct obj_piece *drawn, unsigned count,
                           uint8_t occupied[][FB_W]) {
    static const uint8_t ink[] = {17, 17, 26}, empty[] = {64, 56, 54};
    static const uint8_t green[] = {102, 238, 136}, amber[] = {255, 204, 68};
    static const uint8_t red[] = {255, 85, 68}, spice[] = {102, 204, 255};
    struct unit_bar bars[GAUGE_COUNT];
    unsigned n = objects_bars(bars, GAUGE_COUNT, drawn, count);
    double scale = render_hud && render_hud->map_pixels_per_hud > 0
                       ? render_hud->map_pixels_per_hud : 1.0;
    for (unsigned i = 0; i < n; ++i) {
        const struct unit_bar *b = &bars[i];
        int h = b->cargo < 0 ? 4 : GAUGE_H;
        /* Check the actual footprint on the ground before drawing at the
         * fixed interface scale. At 1:1 this is the original 14 by 4/6. */
        int center = b->x + render_world_offset();
        int half = (int)ceil(GAUGE_W * scale / 2);
        int x = center - half, y = b->top - (int)ceil((h + 1) * scale);
        int bottom = b->top - (int)floor(scale);
        if (x < 0 || center + half > fb_width - 80 * scale || y < 0 || bottom > fb_height)
            continue;
        int clear = 1;
        for (int j = y; j < bottom; ++j)
            for (int k = x; k < center + half; ++k)
                if (occupied[j][k] || plane_hi[j][k] || !plane_any[j][k]) clear = 0;
        if (!clear) continue;
        for (int j = y; j < bottom; ++j) memset(&occupied[j][x], 1, 2 * half);
        struct hud_gauge *gauge = NULL;
        if (render_hud) {
            unsigned slot = render_hud->count++;
            gauge = &render_hud->gauges[slot];
            *gauge = (struct hud_gauge){center, b->top, h, (slot % GAUGE_COLS) * GAUGE_W,
                                         (slot / GAUGE_COLS) * GAUGE_H};
            render_hud->visible = 1;
        }
        const uint8_t *color = 4*b->health <= b->maximum ? red :
                               2*b->health <= b->maximum ? amber : green;
        unsigned fill = (12*b->health + b->maximum-1) / b->maximum;
        for (int j = 0; j < h; ++j)
            for (unsigned k = 0; k < GAUGE_W; ++k) {
                const uint8_t *pixel = ink;
                if (k && k < 13) {
                    if (j == 1 || j == 2) pixel = k <= fill ? color : empty;
                    if (j == 4) pixel = k <= (12*b->cargo+99)/100u ? spice : empty;
                }
                uint8_t *dst = gauge ? render_hud->rgba[gauge->v+j][gauge->u+k] : FB[y+j][x+k];
                memcpy(dst, pixel, 3);
                if (gauge) dst[3] = 255;
            }
    }
}

/* Match the pattern slots from hud_sprite.c and radar.c, independent of
 * link order, palette, flips and animation. Position or priority alone
 * would capture units and selection brackets passing through the sidebar. */
static int hud_piece(unsigned tile, int x, int y) {
    switch (tile) {
    case 0x7b6: case 0x7b8:                      /* credits */
    case 0x794: case 0x7a2:                      /* portrait and health */
    case 0x57f: case 0x7a6: case 0x7b2:          /* lock, icon and progress */
        return x >= 240 && y >= 0 && y < 144;
    case 0x680: case 0x690: case 0x6a0: case 0x6b0: /* radar quadrants */
        return (x == 240 || x == 272) && (y == 144 || y == 176);
    case 0x7a1:                                  /* radar marker */
        return x >= 237 && y >= 141;
    case 0x40e: case 0x412: case 0x416:          /* credit warning */
        return y == 112 && x >= 112 && x <= 176;
    default:
        return 0;
    }
}

/* Sprite attribute table: 8 bytes per entry, linked list via the `next` field.
 * Word 0 = Y, byte 2 = size, byte 3 = link, word 4 = attributes, word 6 = X. */
void render_sprites(void) {
    static int bars = -1;
    if (bars < 0) bars = cfg_bool("DB4A_UNIT_BARS", 0);
    int gameplay = scene_is_gameplay();
    int track = bars && gameplay;
    enum { HW_SPRITES = 80, MARGIN_SPRITES = 256 };
    struct obj_piece drawn[HW_SPRITES + MARGIN_SPRITES];
    unsigned ndrawn = 0;
    uint32_t sat = (uint32_t)(VDP.reg[5] & 0x7F) << 9;
    unsigned idx = 0;
    /* Sprite-to-sprite priority is by position in the link list: the FIRST
     * sprite with an opaque pixel at a position wins, and later sprites never
     * paint over it. Drawing in link order without this mask gets it exactly
     * backwards -- the last sprite wins. Dune stacks a button face (link 9)
     * on top of its red selection border (link 2) at the same coordinates, so
     * without the mask the border vanishes underneath the face. */
    static uint8_t taken[FB_H][FB_W];
    memset(taken, 0, sizeof taken);
    /* The hardware clips sprites to the 320-pixel display window. When we
       pillarbox a 320 composition the bars are NOT part of that window, so a
       sprite hanging off the game's left or right edge must not spill into
       them. In gameplay widescreen the extension IS meant to show more, so
       the clip opens up to the full width there. */
    /* Units in the widened strip must not stand in the fog.
     *
     * The strip shows real map, but the cartridge only reveals what the player
     * has explored -- unexplored squares are drawn as nothing, leaving plain
     * backdrop. A unit whose sprite we recovered can therefore be sitting on
     * ground the player cannot see, which is exactly what was reported: a
     * green unit in the top-left corner over 720/720 pure black pixels.
     *
     * The cartridge never faces this, because it culls those units long before
     * they reach the screen. So the rule is ours to state: in the strip, a
     * sprite is drawn only where the ground beneath it was drawn too. The
     * cartridge's own 320 columns are untouched by this. */
    int strip_end = render_widescreen_gameplay() ? render_world_offset() : 0;
    /* Same rule below the cartridge's own 224 lines. */
    int strip_top = render_widescreen_gameplay() ? 224 : fb_height;

    int spr_bottom = render_widescreen_gameplay() ? fb_height : 224;
    int spr_lo = render_widescreen_gameplay() ? 0 : render_world_offset();
    int spr_hi_x = render_widescreen_gameplay() ? fb_width
                                                : render_world_offset() + 320;
    for (unsigned n = 0; n < HW_SPRITES; n++) {
        uint32_t e = sat + idx * 8u;
        const uint8_t *p = &VDP.vram[e & 0xFFFF];
        int      sy   = (int)(((p[0] << 8) | p[1]) & 0x3FF) - 128;
        unsigned hw   = ((p[2] >> 2) & 3) + 1;      /* width  in cells */
        unsigned hh   = (p[2] & 3) + 1;             /* height in cells */
        unsigned link = p[3] & 0x7F;
        uint16_t att  = (uint16_t)((p[4] << 8) | p[5]);
        int      sx   = (int)(((p[6] << 8) | p[7]) & 0x1FF) - 128;

        unsigned tile = att & 0x7FF;
        unsigned fx = (att >> 11) & 1, fy = (att >> 12) & 1;
        unsigned pal = (att >> 13) & 3;
        int      spr_hi = (att >> 15) & 1;
        int hud = render_hud && gameplay && spr_hi && hud_piece(tile, sx, sy);
        if (hud) {
            render_hud->visible = 1;
            if (sx < 224) render_hud->warning = 1;
        }
        int visible = 0;

        for (unsigned cx = 0; cx < hw; cx++) {
            for (unsigned cy = 0; cy < hh; cy++) {
                unsigned tc = tile + (fx ? (hw - 1 - cx) : cx) * hh
                                   + (fy ? (hh - 1 - cy) : cy);
                for (unsigned py = 0; py < 8; py++) {
                    for (unsigned px = 0; px < 8; px++) {
                        int X = sx + (int)(cx * 8 + px);
                        int Y = sy + (int)(cy * 8 + py);
                        unsigned ix = fx ? 7 - px : px, iy = fy ? 7 - py : py;
                        if (hud) {
                            if ((unsigned)X >= 320 || (unsigned)Y >= 224) continue;
                            uint8_t *dst = render_hud->rgba[Y][X];
                            unsigned c = tile_pixel(tc, ix, iy);
                            if (c && !dst[3]) {
                                cram_rgb(VDP.cram[pal * 16 + c], dst);
                                dst[3] = 255;    /* first sprite wins on this layer too */
                            }
                            continue;
                        }
                        X += render_world_offset();
                        if (X < spr_lo || X >= spr_hi_x || Y < 0 || Y >= spr_bottom) continue;
                        if ((X < strip_end || Y >= strip_top) && !plane_any[Y][X]) {
                            render_fogged++; continue;
                        }
                        unsigned c = tile_pixel(tc, ix, iy);
                        if (c && !taken[Y][X]) {
                            /* Sprite-vs-sprite is settled by link order alone,
                               independent of the priority bit, so this pixel
                               is spoken for either way -- a later sprite never
                               shows through, even a high-priority one over a
                               low-priority winner. */
                            taken[Y][X] = 1;
                            /* Sprite-vs-plane is settled by the priority bit:
                               front to back the hardware orders high sprites,
                               high A, high B, LOW SPRITES, low A, low B. */
                            if (spr_hi || !plane_hi[Y][X]) {
                                cram_rgb(VDP.cram[(pal * 16 + c) & 0x3F], FB[Y][X]);
                                visible = 1;
                            } else
                                render_occluded++;   /* hidden behind the plane */
                        }
                    }
                }
            }
        }
        if (track && visible)
            drawn[ndrawn++] = (struct obj_piece){sx+128, sy+128, p[2], att};
        if (!link) break;
        idx = link;
    }
    /* The margin's own objects, read straight from the game's list.
     *
     * The cartridge culled these to its 320x224 and never put them in the
     * table, so nothing here overlaps what the pass above drew -- the two
     * cover disjoint parts of the screen by construction. No 80-entry cap and
     * no per-band budget applies, because neither is ours to obey.
     *
     * Same rules as the hardware pass otherwise: first sprite wins a pixel,
     * a low-priority sprite loses to a high-priority plane pixel, and nothing
     * is drawn over ground the player has not uncovered. */
    if (render_widescreen_gameplay()) {
        static struct obj_piece mp[MARGIN_SPRITES];
        unsigned mn = objects_margin(mp, MARGIN_SPRITES, render_world_offset(),
                                     fb_height - 224);
        for (unsigned i = 0; i < mn; i++) {
            unsigned hw = ((mp[i].size >> 2) & 3) + 1;
            unsigned hh = (mp[i].size & 3) + 1;
            unsigned tile = mp[i].attr & 0x7FF;
            unsigned fx = (mp[i].attr >> 11) & 1, fy = (mp[i].attr >> 12) & 1;
            unsigned pal = (mp[i].attr >> 13) & 3;
            int spr_hi = (mp[i].attr >> 15) & 1;
            int sx = mp[i].x - 128, sy = mp[i].y - 128;
            int visible = 0;
            for (unsigned cx = 0; cx < hw; cx++)
                for (unsigned cy = 0; cy < hh; cy++) {
                    unsigned tc = tile + (fx ? (hw - 1 - cx) : cx) * hh
                                       + (fy ? (hh - 1 - cy) : cy);
                    for (unsigned py = 0; py < 8; py++)
                        for (unsigned px = 0; px < 8; px++) {
                            int X = sx + (int)(cx * 8 + px) + render_world_offset();
                            int Y = sy + (int)(cy * 8 + py);
                            if (X < 0 || X >= fb_width || Y < 0 || Y >= fb_height) continue;
                            if (taken[Y][X]) continue;
                            if (!plane_any[Y][X]) { render_fogged++; continue; }
                            unsigned ix = fx ? 7 - px : px, iy = fy ? 7 - py : py;
                            unsigned c = tile_pixel(tc, ix, iy);
                            if (!c) continue;
                            taken[Y][X] = 1;
                            if (spr_hi || !plane_hi[Y][X]) {
                                cram_rgb(VDP.cram[(pal * 16 + c) & 0x3F], FB[Y][X]);
                                visible = 1;
                            } else render_occluded++;
                        }
                }
            if (track && visible) drawn[ndrawn++] = mp[i];
        }
    }
    if (track) draw_unit_bars(drawn, ndrawn, taken);

    if (getenv("DB4A_LOG_PRIO")) {
        static int once = 0;
        if (!once++) {
            unsigned lo = 0, hi = 0;
            unsigned i2 = 0;
            for (unsigned n = 0; n < HW_SPRITES; n++) {
                const uint8_t *q = &VDP.vram[(sat + i2 * 8u) & 0xFFFF];
                uint16_t a2 = (uint16_t)((q[4] << 8) | q[5]);
                if ((a2 >> 15) & 1) hi++; else lo++;
                if (!(q[3] & 0x7F)) break;
                i2 = q[3] & 0x7F;
            }
            fprintf(stderr, "[prio] sprites: %u high, %u low\n", hi, lo);
        }
    }
}

int render_write_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", fb_width, fb_height);
    /* Row by row: FB is allocated at FB_W but only fb_width is live. */
    for (int y = 0; y < fb_height; y++) fwrite(FB[y], 3, (size_t)fb_width, f);
    fclose(f);
    return 0;
}
