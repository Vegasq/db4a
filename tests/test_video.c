/* Tests of blocks that cross the hardware boundary. */
#include "unit_fixture.h"
#include "vdp.h"

static void bus_request(void) {
    prepare();
    m68k_write16(0xa11200, 0x100);
    run(0x1520);
    assert(hal_z80_running());
    unsigned long start = hal_io_reads;
    assert(unit_test_step(0x1514) == 0x1514);
    run(0x150c);
    assert(!hal_z80_running() && hal_io_reads == start + 2);
    run(0x1520);
    assert(hal_z80_running());
}

static void check_rows(unsigned base, unsigned pattern, unsigned rows) {
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 8; ++j) {
            uint8_t expected = i < rows ? m68k_read8(0x4ade8 + pattern * 32 + i * 8 + j) : 0;
            assert(VDP.vram[(base + i * 128 + j) & 0xffff] == expected);
        }
    }
}

static void redraw(void) {
    /* X scroll wraps the name table at 128 bytes. Y wraps at 4 KiB.
     * The two planes straddle both a control-word and VRAM boundary. */
    for (unsigned i = 0; i < 4; ++i) {
        prepare();
        vdp_reset();
        unsigned y = i == 1 ? 7 : 0, rows = y ? 2 : 4;
        unsigned cell = y * 64 + 1;
        unsigned overlay = i == 3 ? 51 : 52;
        m68k_write16(0xff7d9c + 4 * cell, overlay << 9 | 511);
        m68k_write16(0xffe00a, 32);
        m68k_write16(0xffe3b6, 32);
        m68k_write16(0xffe3ba, y ? 32 : 0);
        m68k_write16(0xffe024, 0x3f80);
        m68k_write16(0xffe022, 0xff80);
        m68k_write8(0xffc198, i >= 2);
        if (i == 0) {
            CPU.d[0] = 0xfedcc000 | cell;
            run(0x5ee2);
        } else words(0x5ede, cell, 0);
        assert(get_sr() == 0x2310 && CPU.d[7] == 0xdead8887);
        assert(VDP.vram_writes == rows * 8 && VDP.reg_writes == 1 && vdp_autoinc() == 2);
        check_rows(0x3f80, 511, rows);
        check_rows(0xff80, i == 2 ? 0 : overlay, rows);
    }
    prepare();
    vdp_reset();
    m68k_write16(0xffe3ec, 32);
    m68k_write16(0xffe3ee, 32);
    unsigned clipped[] = {64, 66, 1, 9 * 64 + 1};
    for (unsigned i = 0; i < 4; ++i) {
        assert(words(0x5ede, clipped[i], 0) == 0);
        assert(!VDP.vram_writes && !VDP.reg_writes && CPU.imask == 3);
    }
}

static void driver_handshake(void) {
    prepare();
    m68k_write8(0xa01b21, 1);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x14b0;
    for (int i = 0; i < 4; ++i) pc = unit_test_step(pc);
    assert(pc == 0x14e2 && CPU.imask == 7 && m68k_read8(0xa01b20) == 1);
    assert(hal_z80_running());
    pc = unit_test_step(pc);
    for (int i = 0; i < 69; ++i) {
        assert(pc == 0x14e4);
        pc = unit_test_step(pc);
    }
    assert(pc == 0x14e8);
    m68k_write8(0xa01b21, 0);
    for (int i = 0; i < 5; ++i) pc = unit_test_step(pc);
    assert(pc == BACK && CPU.a[7] == SP + 4 && CPU.imask == 3);
    run(0x14ee);
    assert(!m68k_read8(0xa01b20) && CPU.imask == 3 && hal_z80_running());
}

static void driver_upload(void) {
    extern unsigned long hal_z80_writes;
    prepare();
    m68k_write8(0xa01fff, 0xff);
    unsigned long writes = hal_z80_writes;
    run(0x152a);
    assert(!hal_z80_running() && hal_z80_writes == writes + 8192);
    for (unsigned i = 0; i < 8192; ++i) {
        uint8_t expected = i < 0x41d8 - 0x294e ? m68k_read8(0x294e + i) : 0;
        assert(m68k_read8(0xa00000 + i) == expected);
    }
    run(0x156e);
    assert(hal_z80_running());
    static const uint32_t pointers[] = {0x81234567, 0xdeadbeef, 0x01000000, 0xffffff};
    for (unsigned i = 0; i < 4; ++i) m68k_write32(SP + 4 + 4 * i, pointers[i]);
    run(0x1624);
    assert(hal_z80_running() && CPU.imask == 3);
    assert(m68k_read8(0xa00036) == 14);
    assert(m68k_read16(0xa01b40) == 0xff0b);
    for (unsigned i = 0; i < 12; ++i)
        assert(m68k_read8(0xa01b42 + i) == (uint8_t)(pointers[i / 3] >> (8 * (i % 3))));
    m68k_write8(0xa00036, 63);
    m68k_write32(SP + 4, 0x12345678);
    run(0x1664);
    assert(m68k_read8(0xa01b7f) == 0xff && m68k_read16(0xa01b40) == 0x1078);
    run(0x167a);
    assert(m68k_read16(0xa01b42) == 0xff12 && m68k_read8(0xa01b44) == 0x78);
    run(0x16a6);
    assert(m68k_read16(0xa01b45) == 0xff16 && m68k_read8(0xa00036) == 7);
    m68k_write32(SP + 8, 0xabcdef91);
    run(0x175c);
    run(0x1788);
    assert(m68k_read8(0xa00036) == 15);
    assert(m68k_read32(0xa01b47) == 0xff1b7891);
    assert(m68k_read32(0xa01b4b) == 0xff1a7891);
    /* The unused wrappers follow the same ring protocol. Exercise
     * every command across the producer wrap at 63. */
    static const struct { unsigned pc, opcode, bytes; } packets[] = {
        {0x1682, 5, 1}, {0x168a, 12, 0}, {0x1698, 13, 0},
        {0x16b4, 28, 1}, {0x16bc, 29, 1}, {0x16c4, 2, 2},
        {0x16e2, 0, 2}, {0x16ea, 1, 2}, {0x16f2, 20, 2},
        {0x16fa, 5, 3}, {0x171e, 6, 2}, {0x1726, 7, 2},
        {0x172e, 14, 2}, {0x2ddbe, 22, 0}, {0x2dc8c, 12, 0}, {0x2dc92, 13, 0}
    };
    for (unsigned i = 0; i < sizeof packets / sizeof *packets; ++i) {
        uint8_t packet[] = {255, packets[i].opcode, 0x78, 0x91, 0xef};
        unsigned length = packets[i].bytes + 2;
        for (unsigned start = 0; start < 64; ++start) {
            m68k_write8(0xa00036, start);
            run(packets[i].pc);
            assert(m68k_read8(0xa00036) == ((start + length) & 63));
            for (unsigned j = 0; j < length; ++j)
                assert(m68k_read8(0xa01b40 + ((start + j) & 63)) == packet[j]);
        }
    }
    for (unsigned i = 0; i < 256; ++i) {
        m68k_write16(SP + 8, 0xf000 | i);
        m68k_write8(0xa01b22 + i, i ^ 0xa5);
        uint16_t sr = get_sr();
        assert(run(0x1766) == (i ^ 0xa5));
        assert(hal_z80_running() && get_sr() == sr);
    }
}

static void sound_requests(void) {
    prepare();
    m68k_write8(0xa00036, 0);
    m68k_write32(SP + 4, 21);
    run(0x2ddae);
    words(0xa7d8, 64, 0);
    words(0xa8de, 0, 0);
    assert(!m68k_read8(0xa00036));
    m68k_write8(0xffdc51, 1);
    words(0xa7d8, 65, 0);
    words(0xa7d8, 0, 0);
    words(0xa7d8, 6, 0);
    assert(m68k_read16(0xfff800) == 0x012c);
    words(0xa7d8, 7, 0);
    assert(m68k_read16(0xfff800) == 0x012c && !m68k_read8(0xa00036));
    words(0xa7d8, 64, 0);
    assert(m68k_read8(0xa00036) == 3 && m68k_read8(0xa01b42) == 0x48);
    words(0xa8de, 94, 0);
    words(0xa8de, 93, 0);
    words(0xa8de, 1, 0);
    assert(m68k_read8(0xa00036) == 9 && m68k_read16(0xffc8b4) == 64);
    words(0xa8de, 2, 0);
    assert(m68k_read8(0xa00036) == 12);
    m68k_write32(SP + 4, 21);
    run(0x2ddae);
    run(0x2ddca);
    run(0x2ddd6);
    assert(m68k_read8(0xa00036) == 21 && m68k_read8(0xa01b54) == 41);
    words(0xa806, 1, 0);
    assert(m68k_read16(0xffc574) == 0xffff);
    words(0xa806, 1, 0);
    m68k_write8(0xffdc50, 1);
    words(0xa806, 1, 0);
    assert(m68k_read16(0xffc8bc) == 5);
    words(0xa806, 13, 0);
    assert(m68k_read16(0xffc8bc) == 5);
    m68k_write16(0xffc8b8, 8);
    m68k_write32(0xffe016, 0xabcdef);
    words(0xa806, 8, 0);
    assert(m68k_read16(0xffc8b8) == 12);
    assert(m68k_read16(0xffdc52) == 10 && m68k_read16(0xffc574) == 0x2670);
    words(0xa806, 0, 0);
    assert(!m68k_read16(0xffc8bc));
}

static void cursor_sprites(void) {
    prepare();
    run(0x4c58);
    m68k_write16(0xffbf18, 0xf3b0);
    m68k_write16(0xffbf60, 0xf3c0);
    m68k_write16(0xffbf0c, 0x0202);
    m68k_write16(0xfff3b6, 0x6021);
    m68k_write16(PLAYER_HOUSE, 1);
    m68k_write32(0xffbf0e, 0x00010001);
    words(0x4b34, 28, 2);
    assert(m68k_read16(0xfff3b6) == (0x21 | m68k_read16(0x4b30)));
    assert(m68k_read32(0xfff3c8) == m68k_read32(0x60e88 + 16));
    assert(m68k_read32(0xffbf12) == 0x00010001 && !m68k_read32(0xffbf0e));
    words(0x4b34, 28, 2);
    words(0x4b34, 1, -1);
    words(0x4b34, -1, -1);
    words(0x4b34, -1, -1);
    assert(m68k_read32(0xfff3b8) == m68k_read32(0x64fe2));
    assert(m68k_read16(0xfff3b6) == 1 && m68k_read32(0xffbf08) == 0x6483e);
    run(0x4c58);
    run(0x4c6e);
    assert(!m68k_read16(0xffbf0c));
    assert(m68k_read8(0xfff3b7) == 129 && m68k_read8(0xfff3c7) == 128);
}

void video_tests(void) {
    bus_request();
    driver_handshake();
    driver_upload();
    sound_requests();
    cursor_sprites();
    redraw();
}
