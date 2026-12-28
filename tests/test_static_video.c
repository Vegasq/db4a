#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

static void setup(void) {
    prepare();
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int i = 0; i < PAD_COUNT; ++i) pad_set(i, 0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xffe01e, 0x8000);
    m68k_write16(0xffe022, 0xe000);
    m68k_write16(0xffe024, 0xc000);
    m68k_write16(0xc00004, 0x8f02);
}

static void arithmetic(void) {
    prepare();
    uint8_t lo = 0x75, hi = 0x93, tail = 0xb2;
    m68k_write8(0xffe017, lo);
    m68k_write8(0xffe018, hi);
    m68k_write8(0xffe019, tail);
    for (unsigned i = 0; i < 4096; ++i) {
        unsigned bit = ((tail >> 2) - tail - !(hi & 128)) & 1;
        hi = (hi << 1) | (lo >> 7);
        lo = (lo << 1) | ((tail >> 1) & 1);
        tail = (bit << 7) | (tail >> 1);
        assert((uint16_t)run(0xe84) == (tail ^ hi));
        assert(m68k_read8(0xffe017) == lo && m68k_read8(0xffe018) == hi);
        assert(m68k_read8(0xffe019) == tail);
    }
    static const int lengths[] = {0, 1, -1, 256, -1000, 32767, -32768};
    for (unsigned i = 0; i < sizeof lengths / sizeof *lengths; ++i)
        for (unsigned j = 0; j < 256; ++j) {
            CPU.d[0] = j;
            CPU.d[1] = lengths[i];
            run(0xab0);
            if (!(j & 63)) {
                uint16_t x = j == 0 ? lengths[i] : j == 128 ? -lengths[i] : 0;
                uint16_t y = j == 64 ? lengths[i] : j == 192 ? -lengths[i] : 0;
                assert((uint16_t)CPU.d[0] == x && (uint16_t)CPU.d[1] == y);
            }
        }
}

static void diagnostic(void) {
    setup();
    const char fmt[] = "A%s%c%x%%%q\\nZ\\c\\!";
    const char first[] = "ABCD012345FE%";
    for (unsigned i = 0; i < sizeof fmt; ++i) m68k_write8(CTX + i, fmt[i]);
    m68k_write32(INFO, 0x42430000);
    m68k_write32(CTX + 64, INFO);
    m68k_write16(CTX + 68, 'D');
    m68k_write32(CTX + 70, 0x012345fe);
    CPU.a[0] = CTX;
    CPU.a[1] = CTX + 64;
    run(0x2700);
    assert(CPU.a[1] == CTX + 74 && m68k_read16(0xff0000) == 0x0101);
    for (unsigned i = 0; first[i]; ++i) assert(VDP.vram[0xa001 + 2*i] == first[i] - 32);
    assert(VDP.vram[0xa081] == 1);

    CPU.a[6] = 0xc00000;
    CPU.d[0] = 2;
    CPU.a[7] = SP;
    uint32_t pc = 0xa3c;
    for (unsigned i = 0; pc != 0xa74; ++i) {
        assert(i < 1000000);
        unsigned next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(m68k_read16(0xffe00c) == 0x8164 && CPU.imask == 7);
}

static void maps(void) {
    setup();
    assert((uint16_t)words(0x16b74, 0x8245, 7) == 453);
    static const uint16_t cells[] = {0, 63, 64, 2047, 4095};
    for (unsigned n = 0; n < sizeof cells / sizeof *cells; ++n) {
        unsigned cell = cells[n];
        for (unsigned j = 0; j < 4096; ++j) m68k_write16(MAP_CELLS + 4*j, 2);
        words(0x16a68, cell, 0);
        assert(m68k_read16(MAP_CELLS + 4*cell) == 8);
        words(0x16a68, cell, 0);
        assert(m68k_read16(MAP_CELLS + 4*cell) == 9);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                unsigned neighbor = cell + 64*y + x;
                if (neighbor < 4096 && neighbor != cell)
                    assert(m68k_read16(MAP_CELLS + 4*neighbor) == 8);
            }
        unsigned blocked = cell ? cell - 1 : cell + 1;
        m68k_write16(MAP_CELLS + 4*blocked, 1);
        words(0x16a68, blocked, 0);
        assert(m68k_read16(MAP_CELLS + 4*blocked) == 1);
        words(0x16a68, cell, 0);
        assert(m68k_read16(MAP_CELLS + 4*cell) == 8);
    }
    assert(words(0xf05a, 0, 0) == 1);
    assert(words(0xf05a, 1, 0) == 1);
    assert(words(0xf05a, 2, 0) == 0);
    /* Type 2 needs the nine offsets from 0 through 130 inclusive. */
    for (unsigned i = 0; i <= 130; ++i) {
        m68k_write16(MAP_CELLS + i*4, 126);
        m68k_write8(MAP_CELLS + i*4 + 2, 3);
    }
    assert(words(0xf05a, 2, 3) == 1);
    assert(words(0xf05a, 2, 4) == 0);
    for (unsigned layer = 0; layer < 2; ++layer) {
        /* Start one pass four bytes before the row boundary to
         * exchange the first pair after writing the left halves. */
        for (unsigned right = 0; right < 3; ++right) {
            m68k_write16(0xffe3be, right == 1 ? 0x1f0 : 0);
            m68k_write16(0xffe3c0, right == 1 ? 0x70 : 0);
            uint16_t edge = right == 1 ? 0x3f80 : 0xc07c;
            m68k_write16(0xffe022, right ? edge : 0xe000);
            m68k_write16(0xffe024, right ? edge : 0xc000);
            run(layer ? 0x5c8c : 0x5b54);
            if (right) continue;
            unsigned addr = layer ? 0xc000 : 0xe000;
            unsigned src = 0x4ade8 + (layer ? 126*32 : 0);
            for (unsigned i = 0; i < 4; ++i)
                for (unsigned j = 0; j < 8; ++j)
                    assert(VDP.vram[addr + i*128 + j] == m68k_read8(src + i*8 + j));
        }
    }
}

static void transforms(void) {
    setup();
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (unsigned i = 0; i < 4; ++i) m68k_write16(CTX + 2*i, i*0x242);
        CPU.d[0] = 1;
        CPU.d[1] = 3;
        CPU.a[0] = CTX;
        m68k_write32(0xffe012, pass ? 0x4500 : 0);
        run_with_frames(0x57a);
        for (unsigned i = 1; i < 4; ++i) assert(VDP.cram[i] == i*0x242);
    }
    m68k_write32(0xffe012, 0);
    for (unsigned j = 0; j < 2; ++j) {
        for (unsigned i = 0; i < 6; ++i) {
            unsigned addr = 0x4000 + 128*(i/3) + 2*(i%3);
            VDP.vram[addr] = 0;
            VDP.vram[addr+1] = i+1;
        }
        CPU.a[0] = 0x4000;
        CPU.d[0] = 0;
        CPU.d[1] = 0x00030002;
        run(j ? 0xb8e : 0xafe);
        run_with_frames(0xfe4);
        for (unsigned i = 0; i < 6; ++i) {
            unsigned addr = 0x4000 + 128*(i/3) + 2*(i%3);
            unsigned want = j ? 6-i : (i/3)*3 + 3 - (i%3);
            assert(VDP.vram[addr] == 8 && VDP.vram[addr+1] == want);
        }
    }
    CPU.a[0] = 0x4000;
    CPU.a[1] = 0x6000;
    CPU.d[0] = 0;
    CPU.d[1] = 0x00020001;
    CPU.d[2] = 0x00030002;
    /* Mode 3 doubles the source in the project's VDP model. Verify
     * the guest transfer descriptor separately from that conversion. */
    unsigned at = 0xffe02a + m68k_read16(0xffe2ac);
    for (unsigned i = 0; i < 6; ++i) VDP.vram[0x8000+i] = i+1;
    run(0x788);
    assert(m68k_read16(at) == 0x401 && m68k_read32(at + 2) == 0x4000);
    assert(m68k_read32(at + 6) == 0x60840006);
    run_with_frames(0xfe4);
    for (unsigned i = 0; i < 6; ++i)
        assert(VDP.vram[0x6084+i] == i+1);
}

static void writers(void) {
    static const unsigned writer[] = {0x1fe5e, 0x1fee0, 0x22004};
    static const uint16_t font[] = {0x2400, 0x6480, 0x4400};
    for (unsigned i = 0; i < 3; ++i) {
        setup();
        const char s[] = "A\nB\r\x01" "C";
        for (unsigned j = 0; j < sizeof s; ++j) m68k_write8(CTX + j, s[j]);
        m68k_write32(SP + 4, CTX);
        m68k_write16(SP + 8, 3);
        m68k_write16(SP + 10, 2);
        m68k_write16(SP + 12, 2);
        run_with_frames(writer[i]);
        for (unsigned row = 0; row < 3; ++row) {
            unsigned at = 0x8100 + row*128 + (row ? 2 : 6);
            assert((VDP.vram[at]*256 + VDP.vram[at+1]) == (font[i] | ('A'+(int)row)));
        }
    }
}

static void panel(void) {
    setup();
    for (unsigned i = 0; i < 2; ++i) {
        words(0x1fc48, i, 0);
        run_with_frames(0xfe4);
    }
    m68k_write16(SP + 4, 0);
    run_with_frames(0x1fce4);
    assert(m68k_read32(0xffd714) == 0x00b00090);
    for (int down = 1; down >= 0; --down) {
        unsigned button = down ? PAD_DOWN : PAD_UP;
        pad_set(PAD_A, 1);
        assert((uint16_t)run(0x1fd2c) == (down ? 0x4141 : 0x4242));
        pad_set(PAD_A, 0);
        pad_set(button, 1);
        run(0x1fd2c);
        int delta = down ? 24 : -24;
        assert((int16_t)m68k_read16(0xffd71e) == delta);
        run(0x1fd2c);
        pad_set(button, 0);
        for (unsigned tick = 0; tick < 6; ++tick) {
            run_with_frames(0x1fd98);
            delta += down ? -4 : 4;
            assert((int16_t)m68k_read16(0xffd71e) == delta);
            assert(m68k_read16(0xffd716) + delta == (down ? 168 : 144));
        }
    }
    run_with_frames(0x1fd98);
    for (unsigned i = 0; i < 256; ++i)
        assert(m68k_read8(0xff0000 + i) == (m68k_read8(0x64246 + i) ? 17 : 0));
}

static void transfers(void) {
    setup();
    m68k_write16(SP + 4, 2);
    m68k_write16(SP + 6, 4);
    for (unsigned i = 0; i < 512; ++i) VDP.vram[0xe000+i] = 0x77;
    run_with_frames(0x20024);
    for (unsigned i = 0; i < 3; ++i) assert(!VDP.vram[0xe000 + 128*i]);
    assert(VDP.vram[0xe180] == 0x77);
    run_with_frames(0x200ae);
    run_with_frames(0x200d2);
    for (unsigned i = 0; i < 9; ++i) {
        unsigned n = m68k_read16(0x20236 + 6*i);
        for (unsigned j = 0; j < (n ? n : 1); ++j) {
            m68k_write16(SP + 4, i/3);
            m68k_write16(SP + 6, i%3);
            m68k_write16(SP + 8, j);
            run_with_frames(0x2017a);
            run_with_frames(0xfe4);
        }
    }

    CPU.a[0] = 0xff4000;
    run(0x23efc);
    unsigned end = CPU.a[0];
    assert(end >= 0xff4050 && end < 0xff5000 && !(end & 7));
    for (unsigned a = 0xff4000; a < end; a += 8)
        assert(m68k_read8(a + 3) == 1 + (a - 0xff4000)/8);
    assert(!m68k_read32(end) && !m68k_read32(end + 4));
}

static void monitor(void) {
    setup();
    set_sr(0x2700);
    run(0x1e36);
    for (unsigned i = 0; m68k_read8(0x1eb0 + i) != 10; ++i) {
        assert(i < 38);
        assert(VDP.vram[0xa003 + 2*i] == m68k_read8(0x1eb0+i) - 32);
    }
    CPU.a[1] = CTX;
    m68k_write32(CTX, 0x89abcdef);
    assert(unit_test_step(0x279c) == 0x270e);
    assert(CPU.d[0] == 0x89abcdef && CPU.a[1] == CTX + 4);
    assert(unit_test_step(0x47d8) == 0x47e0 && CPU.a[1] == 0x47455443);
    assert(unit_test_step(0x4300) == 0x496);
}

static void services(void) {
    setup();
    CPU.a[0] = CTX;
    CPU.a[1] = INFO;
    run(0x13ee);
    assert(m68k_read32(CTX + 8) == INFO);
    for (unsigned i = 0; i < 256; ++i) {
        CPU.d[0] = i;
        unsigned bit = 1u << (i & 7);
        m68k_write8(CTX+7, i);
        run(0x13ce);
        assert(m68k_read8(CTX+7) == (i | bit));
        run(0x1082);
        assert(m68k_read8(CTX+7) == (i & ~bit));
        run(0x13dc);
        assert(m68k_read8(CTX+7) == (i & ~bit & ~64));
        assert((uint16_t)words(0x2e2ee, i << 8, 0) == i >> 6);
        assert((uint16_t)words(0x12a7c, i, -7) == ((i - 7) & 7));
        m68k_write16(0xffc04c, i);
        assert((uint16_t)run(0x110fe) == i);
    }
    for (unsigned x = 271; x <= 304; ++x)
        for (unsigned y = 47; y <= 72; ++y) {
            m68k_write16(0xffbf12, x);
            m68k_write16(0xffbf14, y);
            assert(run(0xa5ac) == (x >= 272 && x < 304 && y >= 48 && y < 72));
        }
    assert(run(0x47ca) == 0xfffff3b0);
    assert(!run(0x4c4a) && !run(0x4c4e) && !run(0x4c52) && !run(0x4cb6) && !run(0x4cba));

    m68k_write16(0xffbfa4, 2);
    run(0x85ec);
    assert(m68k_read16(0xffbfa4) == 1 && !m68k_read16(0xffe2ac));
    run(0x85ec);
    unsigned timer = m68k_read16(0xffbfa4);
    assert(!(timer & 1) && timer >= 60 && timer <= 120 && m68k_read16(0xffe2ac) == 60);
    for (unsigned i = 0; i < 6; ++i) {
        uint32_t entry = 0xffe02a + i*10, src = m68k_read32(entry+2);
        assert(m68k_read16(entry) == 0x401);
        assert(src >= 0xee0 && src <= 0xf60 && !(src & 31));
        assert(m68k_read16(entry+6) == 0x7e00 + (5-i)*32 && m68k_read16(entry+8) == 32);
    }
}

static void scroll_edge(int x, int y, int dx, int dy, uint16_t base, int alternate) {
    enum { VIEW = 0xffe3ec };
    setup();
    m68k_write16(0xffe022, base);
    m68k_write16(0xffe024, base);
    m68k_write16(VIEW, x);
    m68k_write16(VIEW+2, y);
    for (int i = 0; i < 2; ++i) {
        m68k_write16(VIEW + 16 + 4*i, 32);
        m68k_write16(VIEW + 18 + 4*i, 1536);
    }
    for (unsigned i = 0; i < 4096; ++i) m68k_write16(MAP_CELLS + 4*i, i*97);
    CPU.a[5] = 0xc00004;
    CPU.a[6] = 0xc00000;
    if (!alternate) {
        CPU.d[0] = dx;
        CPU.d[1] = dy;
        run(0x7a2a);
    } else {
        CPU.a[2] = sx16((uint16_t)VIEW);
        m68k_write16(VIEW + 220, dx);
        m68k_write16(VIEW + 222, dy);
        m68k_write32(VIEW + 224, m68k_read32(VIEW));
        CPU.d[0] = alternate;
        run(0x7a4c);
    }
    if (dx && x+dx >= 32 && x+dx <= 1536) {
        x += dx;
        assert(m68k_read32(0xffe3b6) == (uint16_t)(1024-x) * 0x10001u);
    }
    if (dy && y+dy >= 32 && y+dy <= 1536) {
        y += dy;
        assert(m68k_read32(0xffe3ba) == y * 0x10001u);
    }
    assert(m68k_read16(VIEW) == x && m68k_read16(VIEW+2) == y);
    assert(m68k_read32(0xffe3be) == m68k_read32(VIEW));
}

static void edges(void) {
    scroll_edge(32, 32, -1, -1, 0xc000, 0);
    scroll_edge(1536, 1536, 1, 1, 0xc000, 0);
    scroll_edge(64, 64, 0, 0, 0xc000, 1);
    scroll_edge(95, 95, 1, 1, 0xc000, 0);
    scroll_edge(64, 64, -1, -1, 0xc000, -1);
    scroll_edge(512, 256, 1, 1, 0xc000, 0);
    scroll_edge(512, 256, 0, 1, 0xc07c, 0);
    scroll_edge(512, 256, 0, 1, 0xc078, 0);
    scroll_edge(192, 256, 1, 0, 0xc07c, 0);
}

void static_video_tests(void) {
    monitor();
    services();
    edges();
    writers();
    panel();
    transfers();
    maps();
    transforms();
    arithmetic();
    diagnostic();
}
