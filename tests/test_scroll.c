#include "unit_fixture.h"
#include "vdp.h"

enum { CELLS = 0xff7d9c, VIEW = 0xffe3be, SCROLL = 0xffe3ec,
       HOME = 0xffbea4, COUNTDOWN = 0xffbea8, SHAKE = 0xffbf34 };

static uint16_t video_word(unsigned address) {
    return (VDP.vram[address] << 8) | VDP.vram[address + 1];
}

static void strips(void) {
    for (int row = 0; row <= 1; ++row)
    for (int overlay = 0; overlay <= 1; ++overlay)
    for (int wrap = 0; wrap <= 1; ++wrap) {
        prepare();
        vdp_reset();
        unsigned base = overlay ? 0xe000 : 0xc000;
        unsigned start = base + (wrap ? (row ? 126 : 3968) : 0);
        CPU.d[0] = 0xfefe0000;
        CPU.d[1] = 0x5aa50000 | start;
        CPU.d[2] = base;
        CPU.a[3] = CELLS;
        m68k_write16(CELLS, 0x0402);
        m68k_write8(0xffc198, 1);
        m68k_write16(CELLS + (row ? 4 : 256), 0x6802);
        run(row ? (overlay ? 0x764e : 0x75b0) : (overlay ? 0x7504 : 0x7468));
        unsigned stride = row ? 2 : 128;
        unsigned count = row ? (wrap ? 63 : 64) : 32;
        assert(VDP.vram_writes == count);
        assert(vdp_autoinc() == stride);
        assert(video_word(start) == 0x36e);
        unsigned second = wrap ? base : base + stride;
        assert(video_word(second) == (row ? 0x36f : 0x370));
        assert(video_word(second + 3 * stride) == (overlay ? 0 : 0x36e));
        assert(CPU.a[3] == CELLS + count / 4 * (row ? 4 : 256));
    }
}

static void viewport(void) {
    static const int moves[][2] = {{0,0}, {5,4}, {-2,-3}, {18,-16}, {-15,17},
                                  {7,-7}, {-7,7}, {1,0}, {0,1}};
    for (unsigned i = 0; i < sizeof moves / sizeof moves[0]; ++i) {
        int x = moves[i][0], y = moves[i][1];
        prepare();
        vdp_reset();
        m68k_write16(0xffe022, 0xe000);
        m68k_write16(0xffe024, 0xc000);
        m68k_write32(SCROLL, (512u << 16) | 384);
        CPU.d[0] = x;
        CPU.d[1] = y;
        run(0x79ca);
        assert(m68k_read16(SCROLL) == 512 + x && m68k_read16(SCROLL + 2) == 384 + y);
        assert(m68k_read32(VIEW) == m68k_read32(SCROLL));
        if (x) assert(m68k_read32(0xffe3b6) == (512 - x) * 0x10001u);
        if (y) assert(m68k_read32(0xffe3ba) == (384 + y) * 0x10001u);
        assert((int16_t)CPU.d[0] == (x > 7 ? x - 7 : x < -7 ? x + 7 : 0));
        assert((int16_t)CPU.d[1] == (y > 7 ? y - 7 : y < -7 ? y + 7 : 0));
        assert(vdp_autoinc() == 2);
        assert((VDP.vram_writes != 0) == (x || y));
    }
}

static void pending(void) {
    for (int x = -22; x <= 22; x += 11)
    for (int y = -22; y <= 22; y += 11) {
        prepare();
        CPU.a[3] = CTX;
        m68k_write16(CTX + 32, 1);
        m68k_write16(CTX + 38, x);
        m68k_write16(CTX + 40, y);
        run(0x5980);
        int dx = x > 16 ? 16 : x < -16 ? -16 : x;
        int dy = y > 16 ? 16 : y < -16 ? -16 : y;
        assert(m68k_read16(CTX + 32) == (x || y));
        assert((int16_t)m68k_read16(CTX + 34) == dx);
        assert((int16_t)m68k_read16(CTX + 36) == dy);
        assert((int16_t)m68k_read16(CTX + 38) == x - dx);
        assert((int16_t)m68k_read16(CTX + 40) == y - dy);
    }
}

static void shake(void) {
    for (int distance = -8; distance <= 8; distance += 8) {
        prepare();
        assert(run(0x5e26) == 0xdead8880);
        m68k_write16(VIEW, 512 + distance);
        m68k_write16(VIEW + 2, 384 - distance);
        m68k_write32(HOME, (512u << 16) | 384);
        m68k_write16(COUNTDOWN, 2);
        assert(run(0x5e26) == 1 && m68k_read16(COUNTDOWN) == 1);
        for (unsigned axis = 0; axis <= 2; axis += 2) {
            int n = (int16_t)m68k_read16(SHAKE + axis);
            assert(distance ? (n >= -4 && n <= 0) : (n >= 0 && n <= 4));
        }
        if (distance) m68k_write8(0xffe41b, 0x20);
        else assert(run(0x5e26) == 1 && m68k_read16(COUNTDOWN) == 0);
        assert(run(0x5e26) == 1);
        assert(m68k_read16(COUNTDOWN) == 0 && m68k_read32(HOME) == 0);
        assert((int16_t)m68k_read16(SHAKE) == -distance);
        assert((int16_t)m68k_read16(SHAKE + 2) == distance);
    }
}

void scroll_tests(void) {
    strips();
    viewport();
    pending();
    shake();
}
