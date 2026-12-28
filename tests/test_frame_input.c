#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum {
    CURSOR = 0xffbf12, VIEW = 0xffe3be, SCROLL = 0xffe3ec, CLOCKS = 0xffc58c,
    LOWER = 384, UPPER = 1024, PLAY = 0x6d0c, PLACE = 0x608e
};

static void buttons(unsigned bits) {
    for (int i = 0; i < PAD_COUNT; ++i) pad_set(i, (bits >> i) & 1);
}

static void setup(unsigned handler, unsigned camera, int x, int y) {
    prepare();
    CPU.a[7] = SP;
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    buttons(0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8144);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe020, 0xda00);
    m68k_write16(0xffe022, 0xe000);
    m68k_write16(0xffe024, 0xc000);
    m68k_write16(0xffe026, 0x6400);
    m68k_write32(0xffe002, handler);
    m68k_write8(0xffe41e, 0xe0); /* $17CC allows direction repeats */
    m68k_write32(VIEW, camera * 0x10001u);
    m68k_write32(SCROLL, m68k_read32(VIEW));
    m68k_write32(0xffe3ce, (LOWER << 16) | UPPER);
    m68k_write32(0xffe3d2, (LOWER << 16) | UPPER);
    m68k_write16(CURSOR, x);
    m68k_write16(CURSOR + 2, y);
    m68k_write32(CURSOR + 8, (24 << 16) | 24);
    m68k_write32(CURSOR + 12, (296 << 16) | 200);
    m68k_write16(CURSOR + 6, 0xf400);
    m68k_write32(0xfff408, CTX);
    m68k_write16(CTX, 0);
    m68k_write32(0xffbf40, 0x10000);
}

static void frame(unsigned buttons_down) {
    buttons(buttons_down);
    vblank(BACK);
    assert(m68k_read32(SCROLL) == m68k_read32(VIEW));
    assert(!m68k_read8(0xa01b20) && m68k_read16(0xffe006));
}

static void cadence(unsigned handler) {
    setup(handler, 640, 160, 96);
    m68k_write16(0xffbf68, 0x0f07);
    m68k_write32(CLOCKS, 1);
    m68k_write32(0xffe01a, 12345);
    m68k_write32(CLOCKS + 8, 0xffffffff);
    m68k_write16(CLOCKS + 16, 0x0101);
    frame(0);
    assert(!m68k_read32(CLOCKS) && m68k_read32(CLOCKS + 4) == 12345);
    assert(!m68k_read32(CLOCKS + 8) && m68k_read32(CLOCKS + 12) == 1);
    assert(m68k_read16(0xffbf68) == 0x800 && VDP.dma_transfers == 2);
    for (int i = 0; i < 128; ++i) assert(VDP.vram[0x57c0 + i] == m68k_read8(0x6c8c + i));
    m68k_write16(CLOCKS + 16, 0);
    frame(0);
    assert(m68k_read32(CLOCKS + 12) == 1 && VDP.dma_transfers == 3);
    assert(m68k_read16(0xffbf68) == 0x801);
    m68k_write8(0xffbf7f, 1);
    frame(10);
    assert(m68k_read32(CURSOR) == ((160u << 16) | 96));
    m68k_write8(0xffbf7f, 0);
    m68k_write32(0xffbea4, 0x02820283);
    frame(0);
    assert(m68k_read32(VIEW) == 0x02820283);
}

static void directions(unsigned handler) {
    for (int direction = 0; direction < 16; ++direction) {
        setup(handler, 640, 160, 96);
        m68k_write32(0xffbf40, 0x32000);
        frame(direction);
        bool invalid = (direction & 3) == 3 || (direction & 12) == 12;
        int dx = (direction & 8 ? 3 : 0) - (direction & 4 ? 3 : 0);
        int dy = (direction & 2 ? 3 : 0) - (direction & 1 ? 3 : 0);
        assert(m68k_read16(CURSOR) == 160 + (invalid ? 0 : dx));
        assert(m68k_read16(CURSOR + 2) == 96 + (invalid ? 0 : dy));
    }
    static const char codes[] = {'A', 'B', 'C', 'S'};
    for (unsigned i = PAD_A; i <= PAD_START; ++i) {
        setup(handler, 640, 160, 96);
        frame(1u << i);
        assert(m68k_read8(CURSOR + 24) == codes[i - PAD_A]);
        assert(m68k_read16(0xffc02c) == (i != PAD_C));
        assert(m68k_read16(0xffc240) == 23 * 64 + 25);
    }
}

/* Exercise all four copies of the fractional velocity ramp, even
 * the near and far limits that the long replay does not visit. */
static void bounds(unsigned handler) {
    int x = handler == PLACE ? 104 : 120;
    int y = handler == PLACE ? 66 : 82;
    for (int delta = -1; delta <= 1; delta += 2) {
        setup(handler, 640, x + (delta < 0 ? -1 : 81), y + (delta < 0 ? -1 : 61));
        frame(0);
        assert(m68k_read16(VIEW) == 640 + delta && m68k_read16(VIEW + 2) == 640 + delta);
        setup(handler, 640, x + (delta < 0 ? -60 : 140), y + (delta < 0 ? -60 : 120));
        frame(0);
        assert(m68k_read16(VIEW) == 640 + 3 * delta);
        assert(m68k_read16(VIEW + 2) == 640 + 3 * delta);
    }
    setup(handler, LOWER, 24, 24);
    frame(5);
    assert(m68k_read32(CURSOR) == ((24u << 16) | 24));
    assert(m68k_read32(VIEW) == LOWER * 0x10001u);
    setup(handler, UPPER - 1, 296, 200);
    frame(10);
    assert(m68k_read32(VIEW) == (UPPER - 1) * 0x10001u);
    if (handler == PLACE) assert(m68k_read32(CURSOR) == ((288u << 16) | 192));
    else assert(m68k_read32(CURSOR) == ((296u << 16) | 200));
    setup(handler, 640, 160, 96);
    m68k_write16(0xffbf4a, 1);
    frame(10 | (1 << PAD_C));
    assert(m68k_read32(VIEW) == 647u * 0x10001u && !m68k_read16(0xffbf4a));
    frame(10 | (1 << PAD_C));
    assert(m68k_read16(0xffe41a) == 0x2a2a);
    assert(m68k_read32(VIEW) == 661u * 0x10001u);
    if (handler == PLAY) {
        m68k_write8(0xffe41e, 255);
        frame(10 | (1 << PAD_C));
        assert(m68k_read16(0xffe41a) == 0x202a && m68k_read32(VIEW) == 661u * 0x10001u);
    }
    setup(handler, LOWER, 24, 24);
    frame(5 | (1 << PAD_C));
    assert(m68k_read32(CURSOR) == ((24u << 16) | 24));
    setup(handler, UPPER - 1, 296, 200);
    frame(10 | (1 << PAD_C));
    assert(m68k_read32(VIEW) == (UPPER - 1) * 0x10001u);
    if (handler == PLACE) assert(m68k_read32(CURSOR) == ((287u << 16) | 191));
    else assert(m68k_read32(CURSOR) == ((296u << 16) | 200));
}

void frame_input_tests(void) {
    for (int place = 0; place < 2; ++place) {
        unsigned handler = place ? PLACE : PLAY;
        cadence(handler);
        directions(handler);
        bounds(handler);
    }
    setup(PLAY, 640, 160, 96);
    m68k_write16(CURSOR + 32, -1);
    m68k_write16(CURSOR + 38, -25);
    frame(0);
    assert((int16_t)m68k_read16(CURSOR + 38) == -9);
    setup(PLACE, 640, 161, 97);
    m68k_write16(0xffbf48, 5);
    frame(0);
    assert(m68k_read32(CURSOR) == ((159u << 16) | 95));
    setup(PLACE, 640, 160, 96);
    m68k_write16(0xffbf48, 5);
    frame(0);
    assert(m68k_read32(CURSOR) == ((160u << 16) | 96));
    for (int previous = 5; previous <= 10; previous += 5) {
        setup(PLACE, 640, 161, 97);
        m68k_write16(0xffbf48, previous);
        frame(1);
        setup(PLACE, 640, 161, 97);
        m68k_write16(0xffbf48, previous);
        frame(4);
    }
    buttons(0);
}
