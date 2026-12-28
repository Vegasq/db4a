/* Exercise both directions of the intrusive sprite list. */
#include "unit_fixture.h"

enum { POOL = 0xfff3a8, FIRST = 0xe6a8, SMALL = 0xfff5b0, BASE = 0xf3b0 };

void init_sprites(void) {
    CPU.a[0] = sx16(FIRST);
    CPU.a[1] = sx16(POOL & 0xffff);
    run(0x131e);
    assert(m68k_read16(POOL + 2) == FIRST && !m68k_read16(POOL + 4));
}

static uint32_t add_sprite(unsigned id, unsigned y, unsigned layer, unsigned flags) {
    uint32_t pos = 0xff7200 + 8*id;
    m68k_write16(pos, y);
    m68k_write8(pos + 4, layer);
    CPU.a[1] = sx16(SMALL & 0xffff);
    CPU.a[0] = 0xff7400;
    CPU.d[0] = pos;
    CPU.d[1] = flags;
    run(0x1000);
    return CPU.a[0];
}

static void remove_sprite(uint32_t node) {
    CPU.a[0] = node;
    CPU.a[1] = sx16(SMALL & 0xffff);
    run(0x1360);
    assert(!CPU.imask && !m68k_read32(node) && m68k_read16(SMALL + 2) == (uint16_t)node);
}

static void verify_nodes(unsigned count) {
    uint16_t from = m68k_read16(SMALL + 4), prev = 0;
    unsigned last = UINT32_MAX;
    for (unsigned i = 0; i < count; ++i) {
        assert(from && m68k_read16(sx16(from) + 12) == prev);
        uint32_t pos = m68k_read32(sx16(from));
        unsigned key = m68k_read8(pos + 4)*65536u + m68k_read16(pos);
        assert(key <= last);
        last = key;
        prev = from;
        from = m68k_read16(sx16(from) + 14);
    }
    assert(!from);
}

enum {
    SAT = 0xffe428, BANDS = 0xfff700, POS = 0xff7000,
    DESC = 0xff6000, OBJ = 0xfff3b0, EMIT = 0x1088
};

static void scene(unsigned pieces, unsigned width) {
    prepare();
    m68k_write32(OBJ, POS);
    m68k_write32(OBJ + 8, DESC);
    m68k_write16(OBJ + 6, 0x4842);
    m68k_write16(DESC, pieces - 1);
    for (unsigned i = 0; i < pieces; ++i) {
        uint32_t p = DESC + 2 + 12*i;
        m68k_write16(p, width);
        m68k_write16(p + 2, 32);
        m68k_write16(p + 6, 0x300);
        m68k_write16(p + 8, i + 1);
        m68k_write16(p + 10, i);
    }
}

static void emit(int x, int y) {
    m68k_write16(POS, x);
    m68k_write16(POS + 2, y);
    CPU.a[0] = OBJ;
    run(EMIT);
    assert(m68k_read8(0xfff3ae) == 255);
}

static void clipping(void) {
    scene(1, 16);
    CPU.a[0] = 0;
    run(EMIT);
    assert(!m68k_read32(SAT));
    emit(320, 0);
    assert(!m68k_read32(SAT));
    emit(0, 224);
    assert(!m68k_read32(SAT));
    emit(-17, 0);
    assert(!m68k_read32(SAT));
    emit(0, -33);
    assert(!m68k_read32(SAT));
    emit(-16, -32);
    assert(m68k_read16(SAT) == 96 && m68k_read16(SAT + 6) == 112);
    assert(!m68k_read8(BANDS));
    emit(319, 223);
    assert(m68k_read16(SAT + 6) == 447 && m68k_read8(BANDS + 7) == 1);
    emit(0, -31);
    assert(m68k_read16(SAT) == 97 && m68k_read8(BANDS) == 1);

    scene(2, 8);
    m68k_write16(OBJ + 6, 0x4804);
    m68k_write16(DESC + 22, 0x2002);
    m68k_write8(POS + 0x68, 3);
    m68k_write16(0xffe3be, 31);
    m68k_write16(0xffe3c0, 19);
    emit(100*8, 50*8);
    assert(m68k_read16(SAT) == 209 + (int16_t)m68k_read16(0x1172));
    assert(m68k_read16(SAT + 6) == 147 + (int16_t)m68k_read16(0x1170));
    assert(m68k_read16(SAT + 4) == 0x4801 && m68k_read16(SAT + 12) == 0x2802);
    assert(m68k_read16(SAT + 2) == 0x301 && m68k_read16(SAT + 10) == 0x300);

    scene(81, 8);
    m68k_write16(OBJ + 6, 0x40);
    m68k_write32(SAT + 80*8, 0xfeedface);
    emit(0, 0);
    assert(m68k_read16(SAT + 79*8 + 4) == 80);
    assert(!m68k_read8(SAT + 79*8 + 3));
    assert(m68k_read32(SAT + 80*8) == 0xfeedface);
}

static void blink_tests(void) {
    scene(1, 16);
    m68k_write8(OBJ + 7, 0xc0);
    emit(0, 0);
    assert(!m68k_read32(SAT));
    m68k_write8(OBJ + 7, 0x68);
    m68k_write16(OBJ + 4, 0x0102);
    static const uint8_t counters[] = {0, 2, 1, 0, 2, 1, 0};
    for (int i = 0; i < 7; i++) {
        emit(0, 0);
        assert(m68k_read8(OBJ + 4) == counters[i]);
        assert((m68k_read16(SAT) != 0) == (i == 0 || i >= 4));
    }
    m68k_write8(OBJ + 7, 0x60);
    emit(0, 0);
    assert(!m68k_read16(SAT) && m68k_read8(OBJ + 7) == 0x60);
    m68k_write8(OBJ + 4, 0);
    m68k_write8(OBJ + 7, 0x70);
    emit(0, 0);
    assert(m68k_read16(SAT) == 128 && m68k_read8(OBJ + 7) == 0x70);
}

static void crowd_tests(void) {
    /* 18 objects of two tiles each exceed both thresholds by two
     * objects. Consecutive frames hide pieces 1..2 then 3..4. */
    scene(18, 16);
    emit(0, 1);
    assert(m68k_read8(BANDS + 9) == 31 && m68k_read8(BANDS + 25) == 4);
    assert(m68k_read8(BANDS + 33) == 2 && m68k_read16(SAT + 6) == 128);
    m68k_write8(0xffe007, 1);
    emit(0, 1);
    assert(m68k_read16(SAT + 6) == 130 && m68k_read8(BANDS + 9) == 225);
    emit(0, 1);
    assert(m68k_read16(SAT + 6) == 128 && m68k_read16(SAT + 22) == 132);
    for (int phase = 0; phase < 2; ++phase) {
        m68k_write8(BANDS + 9, phase ? 225 : 31);
        m68k_write8(BANDS + 25, 6);
        m68k_write8(BANDS + 33, 0);
        emit(0, 1);
        assert(m68k_read16(SAT + 6) == (phase ? 128 : 131));
        if (phase) assert(m68k_read16(SAT + 30) == 134);
    }
}

void sprite_list_tests(void) {
    clipping();
    blink_tests();
    crowd_tests();
    prepare();
    CPU.a[0] = sx16(BASE);
    CPU.a[1] = sx16(SMALL & 0xffff);
    run(0x131e);
    assert(!m68k_read16(sx16(BASE + 16*31) + 14));
    uint32_t nodes[32];
    for (unsigned i = 0; i < 32; i++) {
        nodes[i] = add_sprite(i, i*73 % 11, i % 4, i == 2 ? 0x10000 : 0);
        assert(nodes[i] == sx16(BASE + 16*i) && !CPU.imask);
        verify_nodes(i+1);
    }
    assert(!m68k_read16(SMALL + 2));
    CPU.a[2] = 0x12345678;
    assert(add_sprite(32, 0, 0, 0) == 0x12345678);
    assert(m68k_read8(nodes[2] + 7) == 32);
    for (int i = 0; i < 32; i++) {
        remove_sprite(nodes[i]);
        verify_nodes(31 - i);
    }

    CPU.a[0] = nodes[0];
    run(0x13f4);
    run(0x1316);
    assert(m68k_read8(nodes[0] + 7) == 128);
    run(0x13e4);
    assert(!m68k_read8(nodes[0] + 7));
    run(0x13d4);
    assert(m68k_read8(nodes[0] + 7) == 64);
    CPU.d[0] = 0;
    run(0x13b8);
    assert(m68k_read8(nodes[0] + 7) == 64);

    /* Reposition the head toward the tail and the tail toward the
     * head. In the latter case a zero next pointer is compared to D0. */
    uint32_t a = add_sprite(0, 3, 1, 0);
    uint32_t b = add_sprite(1, 1, 1, 0);
    m68k_write16(m68k_read32(a), 0);
    CPU.a[0] = a;
    CPU.a[1] = sx16(SMALL & 0xffff);
    run(0x13f4);
    verify_nodes(2);
    assert(m68k_read16(SMALL + 4) == (uint16_t)b);
    m68k_write16(m68k_read32(a), 4);
    CPU.a[0] = a;
    run(0x13f4);
    verify_nodes(2);
    assert(m68k_read16(SMALL + 4) == (uint16_t)a);
    uint32_t c = add_sprite(2, 0, 1, 0);
    m68k_write16(m68k_read32(c), 2);
    CPU.a[0] = c;
    CPU.a[1] = sx16(SMALL & 0xffff);
    run(0x13f4);
    verify_nodes(3);
    assert(m68k_read16(c + 12) == (uint16_t)a && m68k_read16(c + 14) == (uint16_t)b);
}
