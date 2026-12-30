/* Verify the pixels behind the HUD, independent of the CPU comparison. */
#include "unit_fixture.h"
#include "render.h"
#include "vdp.h"
#include <string.h>

enum {
    PORTRAIT = 0xffc732, HEALTH = 0xffc736, ICON = 0xffc73c, PROGRESS = 0xffc740,
    LOCK = 0xffc750, QUEUE = 0xffe02a, TAIL = 0xffe2ac, BAR = 0xffc758
};

static bool hidden(unsigned handle) {
    return (m68k_read8(sx16(m68k_read16(handle)) + 7) & 128) != 0;
}

static void setup(void) {
    prepare();
    init_sprites();
    run(0x9c2a);
    assert(hidden(PORTRAIT) && hidden(HEALTH) && hidden(ICON) && hidden(PROGRESS));
    assert(m68k_read16(PORTRAIT + 2) == 0xffff && m68k_read16(ICON + 2) == 0xffff);
}

static void picture(void) {
    setup();
    run(0x9bda);
    CPU.a[1] = sx16(0xf3a8);
    run(0x9bc8);
    assert(m68k_read16(0xffc858) && m68k_read16(0xffc862));
    run(0x9cf0);
    assert(!hidden(LOCK) && m68k_read16(0xffc724));
    run(0x9cdc);
    assert(hidden(LOCK) && !m68k_read16(0xffc724));
    for (int i = 0; i < 2; ++i) {
        unsigned handle = i ? ICON : PORTRAIT, pc = i ? 0x9942 : 0x98dc;
        unsigned dest = i ? 0xf4c0 : 0xf280;
        m68k_write16(TAIL, 0);
        words(pc, 0, 0);
        words(pc, -1, 0);
        assert(!m68k_read16(TAIL) && hidden(handle));
        words(pc, 7, 0);
        assert(!m68k_read16(TAIL) && hidden(handle) && m68k_read16(handle + 2) == 7);
        words(pc, 64, 0);
        assert(!hidden(handle) && m68k_read16(TAIL) == 10);
        unsigned attr = sx16(m68k_read16(handle)) + 6;
        assert((m68k_read16(attr) & 0x6000) == 0x2000);
        assert(m68k_read16(QUEUE + 6) == dest && m68k_read16(QUEUE + 8) == 192);
        words(pc, 2, 0);
        assert((m68k_read16(attr) & 0x6000) == 0x6000 && m68k_read16(TAIL) == 20);
        run(i ? 0x9b9e : 0x9b80);
        assert(hidden(handle));
        words(pc, 2, 0);
        assert(!hidden(handle) && m68k_read16(TAIL) == 20);
    }
    run(0x9baa);
    assert(hidden(ICON) && hidden(PROGRESS) && m68k_read32(PROGRESS + 2) == UINT32_MAX);
}

static void pixels(unsigned base, unsigned width, unsigned colour) {
    for (unsigned y = 0; y < 6; ++y) {
        for (unsigned x = 0; x < 32; ++x) {
            unsigned pos = base + 8 + (x / 8)*32 + y*4 + (x % 8)/2;
            unsigned v = m68k_read8(pos);
            v = x & 1 ? v & 15 : v >> 4;
            unsigned want = x >= width ? 0 : !y || y == 5 || !x || x + 1 == width ? 12 : colour;
            assert(v == want);
        }
    }
}

static void fractions(void) {
    for (unsigned hp = 1; hp <= 34; ++hp) {
        setup();
        words(0x96c6, hp, 32);
        unsigned width = hp < 32 ? hp : 32;
        unsigned colour = width <= 8 ? 4 : width <= 24 ? 2 : 6;
        assert(!hidden(HEALTH) && m68k_read32(HEALTH + 2) == (hp << 16 | 32));
        pixels(BAR, width, colour);
        words(0x96c6, hp, 32);
        assert(m68k_read16(TAIL) == 10);
        assert(m68k_read32(QUEUE + 2) == BAR && m68k_read32(QUEUE + 6) == 0xf4400040);
        words(0x9856, 32, hp);
        pixels(BAR + 128, width, 7);
        assert(!hidden(PROGRESS));
        words(0x9856, 32, hp);
        assert(m68k_read16(TAIL) == 20);
    }
    setup();
    words(0x96c6, 0, 10);
    words(0x96c6, 10, 0);
    words(0x9856, -1, 3);
    words(0x9856, 3, -1);
    assert(!m68k_read16(TAIL));
    words(0x96c6, 1, 3);
    pixels(BAR, 11, 2);
    words(0x96bc, 3, 1);
    pixels(BAR + 128, 11, 7);
    words(0x96ac, 3, 2);
    pixels(BAR + 128, 22, 3);
    words(0x9856, 5, 0);
    assert(hidden(PROGRESS));
}

static void separate_hud(void) {
    static struct hud_layer layer;
    prepare();
    vdp_t saved = VDP;
    memset(&VDP, 0, sizeof VDP);
    m68k_write32(0xffe002, 0x6d0c);
    VDP.reg[1] = 0x40;
    VDP.reg[5] = 0x60;
    VDP.cram[1] = 0xe;
    VDP.cram[2] = 0xe0;
    /* Portrait and selection bracket at the same position. Both have
     * high priority. The bracket should still be visible on the map. */
    const uint8_t entries[] = {
        0, 176, 14, 1, 0x87, 0x94, 1, 144,
        0, 176,  7, 0, 0x87, 0xbc, 1, 144
    };
    memcpy(VDP.vram + 0xc000, entries, sizeof entries);
    VDP.vram[0x794 * 32] = 0x11;
    VDP.vram[0x7bc * 32] = 0x22;
    render_hud = &layer;
    render_frame();
    assert(layer.visible && layer.rgba[48][272][0] && layer.rgba[48][272][3]);
    assert(!layer.rgba[48][274][3]);
    assert(!FB[48][272][0] && FB[48][272][1]);
    m68k_write32(0xffe002, 0); /* same sprites in a non-gameplay composition */
    render_frame();
    assert(!layer.visible && !layer.rgba[48][272][3]);
    assert(FB[48][272][0] && !FB[48][272][1]);
    render_hud = NULL;
    VDP = saved;
}

void hud_sprite_tests(void) {
    picture();
    fractions();
    separate_hud();
}
