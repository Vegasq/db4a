/* Exercise the map view in both power states and at both scales. */
#include "unit_fixture.h"
#include "vdp.h"

enum {
    VIEW = 0xffbf4c, ZOOM = 0xffbf51, VIEW_SPRITE = 0xffbf52,
    RADAR_SPRITE = 0xffbf58, ROW = 0xffbf6a, ONLINE = 0xffbf6c,
    SEQUENCE = 0xffbf6e, DELAY = 0xffbf72, DISPLAY = 0xffbf7c,
    TAIL = 0xffe2ac, HEAD = 0xffe2aa
};

static void initialize(void) {
    prepare();
    vdp_reset();
    init_sprites();
    run(0x4e6e);
    assert(m68k_read16(VIEW_SPRITE) == 0xe6a8 && (uint16_t)run(0x50ca) == 0xe6b8);
    assert(m68k_read16(TAIL) == 10);
    m68k_write16(HEAD, 10);
}

static void power(void) {
    initialize();
    assert(!words(0x1a7fa, 1, 0));
    m68k_write16(HOUSE_BASE + 0x1c, 15);
    m68k_write16(HOUSE_BASE + 0x1a, 14);
    m68k_write32(HOUSE_BASE + 0x0e, 1 << 18);
    assert(!words(0x1a7fa, 0, 0));
    m68k_write16(HOUSE_BASE + 0x1a, 15);
    m68k_write8(DISPLAY, 1);
    assert(words(0x1a7fa, 0, 0) == 1 && last_sound == 62);
    assert(m68k_read16(HOUSE_BASE + OBJECT_FLAGS) == 17 && m68k_read8(ONLINE) == 255);
    assert(!words(0x1a7fa, 0, 0));
    assert(m68k_read32(SEQUENCE) == 0x68c16 && !m68k_read16(DELAY));
    m68k_write16(0xfffffe, 1);
    run(0x5124);
    assert(m68k_read16(DELAY) == 5 && m68k_read16(TAIL) == 20);
    assert(m68k_read32(0xffe036) == 0x689ca && m68k_read32(0xffe03a) == 0xd0000100);
    run(0x5124);
    assert(m68k_read16(DELAY) == 4 && m68k_read16(TAIL) == 20);
    m68k_write16(0xfffffe, 5);
    for (int i = 0; i < 19; ++i) run(0x5124);
    assert(!m68k_read32(SEQUENCE) && m68k_read16(ROW) == 1 && !m68k_read16(DELAY));
    m68k_write16(HOUSE_BASE + 0x1c, 16);
    last_sound = 0;
    assert(!words(0x1a7fa, 0, 0) && last_sound == 62);
    assert(m68k_read32(SEQUENCE) == 0x68bca && !m68k_read8(ONLINE));
    assert(m68k_read16(HOUSE_BASE + OBJECT_FLAGS) == 1);
    assert(VDP.vram_writes == 65 * 16);
    m68k_write8(DISPLAY, 2);
    m68k_write16(HOUSE_BASE + 0x1c, 0);
    assert(words(0x1a7fa, 0, 0) && m68k_read8(ONLINE));
    m68k_write16(ROW, 14);
    assert(words(0x1a7fa, 0, 0) && !m68k_read16(ROW));
    m68k_write8(DISPLAY, 0);
    m68k_write32(HOUSE_BASE + 0x0e, 0);
    assert(!words(0x1a7fa, 0, 0) && m68k_read16(HOUSE_BASE + OBJECT_FLAGS) == 1);
}

static void view(void) {
    prepare();
    run(0x54c8);
    run(0x54e4);
    initialize();
    m68k_write16(0xffe3ec, 192);
    m68k_write16(0xffe3ee, 112);
    run(0x54e4);
    assert(m68k_read16(VIEW) == 246 && m68k_read16(VIEW + 2) == 147);
    assert(m68k_read8(0xffe6af) & 128);
    m68k_write8(DISPLAY, 1);
    words(0x50d2, 1, 0);
    assert(m68k_read16(VIEW) == 252 && m68k_read16(VIEW + 2) == 151);
    assert(!(m68k_read8(0xffe6af) & 128));
    assert(VDP.vram_writes == 64 * 16 && !m68k_read16(TAIL));
    assert(VDP.vram[0xd000] == 0x44 && VDP.vram[0xd004] == 0x4c);
    assert(VDP.vram[0xd084] == 0xcc && VDP.vram[0xd387] == 0xc4);
    run(0x54c8);
    assert(VDP.vram_writes == 130 * 16 && m68k_read16(ROW) == 66);
}

static void scan(unsigned zoom, unsigned online) {
    prepare();
    vdp_reset();
    m68k_write8(ZOOM, zoom);
    m68k_write8(ONLINE, online);
    m68k_write16(ROW, 33);
    unsigned first = zoom ? (16 + 16) * 64 + 16 : 33 * 64;
    uint32_t rival = m68k_read32(BUILDING_TABLE + 4);
    m68k_write8(rival + HOUSE, 1);
    occupy(first + 1, 32, 1);
    occupy(first + 2, 32, 2);
    occupy(first + 3, 16, 2);
    occupy(first + 4, 32, 255);
    occupy(first + 5, 32, 0);
    m68k_write16(MAP_CELLS + 4 * (first + 4), 42);
    m68k_write16(MAP_CELLS + 4 * (first + 5), 42 << 9);
    m68k_write16(0xfff3f0, 0x0203);
    run(0x5124);
    assert(VDP.vram_writes == 16 && m68k_read16(ROW) == 34);
    uint8_t *line = VDP.vram + 0xd404;
    if (zoom) {
        assert(line[0] == (online ? 0x40 : 0x4c) && line[1] == 0x44);
        assert(line[2] == (online ? 0x77 : 0xcc) && line[3] == (online ? 0x66 : 0xcc));
        assert(line[128] == (online ? 0x88 : 0xcc) && line[129] == (online ? 0x88 : 0xcc));
    } else {
        assert(line[0] == 0x44 && line[1] == (online ? 0x76 : 0xcc));
        assert(line[2] == (online ? 0x88 : 0xcc));
        assert(m68k_read8(0xfff3d0) == 0x23);
    }
}

void radar_tests(void) {
    power();
    view();
    for (int i = 0; i < 4; ++i) scan(i & 1, i >> 1);
}
