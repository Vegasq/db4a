/* $007468..$007A26. The planes are rings of 64 x 32 pattern names.
 * A map cell supplies a 4 x 4 array of words, in row-major order.
 * D0 selects the word within that array, D1 is the VRAM destination,
 * D2 the plane base and A3 the first of the four-byte map cells. */
#include "unit_internal.h"

enum {
    CELLS = 0xff7d9c, PATTERNS = 0x4ade8, CONTROL = 0xc00004, DATA = 0xc00000,
    VIEW_X = 0xffe3be, VIEW_Y = 0xffe3c0, SCROLL = 0xffffe3ec,
    HOME = 0xffbea4, COUNTDOWN = 0xffbea8, OFFSET = 0xffbf34
};

static void set_destination(uint32_t address, bool row) {
    m68k_write16(CONTROL, row ? 0x8f02 : 0x8f80);
    uint32_t shifted = address << 2;
    uint32_t parts = (shifted & 0xffff0000u) | ((uint16_t)shifted >> 2);
    uint32_t command = add32(parts, 0x4000);
    CPU.d[3] = (command << 16) | (command >> 16);
    /* Both halves pass through guest memory, leaving a stack copy. */
    save(CPU.d[3]);
    for (unsigned i = 0; i < 2; ++i) {
        uint16_t port = m68k_read16(CPU.a[7]);
        CPU.a[7] += 2;
        m68k_write16(CONTROL, port);
        flags_logic16(port);
    }
}

/* Split the strip at the plane boundary. D6 is the DBRA counter and
 * D5 remembers its initial value so we can compute the second run. */
static uint32_t begin_strip(bool row, uint32_t loop) {
    CPU.cycles += row ? 230 : 210;
    uint16_t dest = CPU.d[1];
    set_destination(dest, row);
    CPU.d[7] = row ? 63 : 31;
    if (row) {
        uint16_t end = (dest + 128) & 0xff80;
        word(6, sub16(asr16(end - dest, 1), 1));
    } else {
        CPU.d[6] = CPU.d[2];
        word(6, asr16(CPU.d[6] + 0xffe - dest, 7));
    }
    move_word(5, CPU.d[6]);
    CPU.a[4] = PATTERNS;
    return loop;
}

static uint32_t write_pattern(bool row, bool overlay, uint32_t step) {
    CPU.cycles += (row ? 110 : 106) - (overlay ? 32 : 0);
    if (!overlay) CPU.d[3] = m68k_read16(CPU.a[3]) & 511;
    word(3, add16(CPU.d[3] << (overlay ? 4 : 5), CPU.d[0]));
    m68k_write16(DATA, m68k_read16(CPU.a[4] + sx16(CPU.d[3])));
    word(0, add16(CPU.d[0], row ? 2 : 8));
    if (row) {
        move_word(3, CPU.d[0] & 7);
        return CPU.z ? step : step + 4;
    }
    cmp16(CPU.d[0], 32);
    return cond_lt() ? step + 8 : step;
}

static uint32_t strip(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x7468: return begin_strip(false, 0x74a2);
    case 0x7504: return begin_strip(false, 0x753e);
    case 0x75b0: return begin_strip(true, 0x75f0);
    case 0x764e: return begin_strip(true, 0x768e);
    case 0x753e: case 0x768e:
        CPU.d[3] = m68k_read8(CPU.a[3]) & 0xfe;
        flags_logic8(m68k_read8(0xffc198));
        return resume(58, CPU.z ? pc + 24 : pc + 16);
    case 0x754e: case 0x769e:
        cmp16(CPU.d[3], 0x67);
        return resume(22, cond_lt() ? pc + 8 : pc + 6);
    case 0x7554: case 0x76a4:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, pc + 2);
    case 0x74a2: return write_pattern(false, false, 0x74be);
    case 0x7556: return write_pattern(false, true, 0x756a);
    case 0x75f0: return write_pattern(true, false, 0x760e);
    case 0x76a6: return write_pattern(true, true, 0x76bc);
    case 0x74be: case 0x756a:
        word(0, sub16(CPU.d[0], 32));
        CPU.a[3] += 256;
        return resume(24, pc + 8);
    case 0x760e: case 0x76bc:
        word(0, sub16(CPU.d[0], 8));
        CPU.a[3] += 4;
        return resume(16, pc + 4);
    case 0x74c6: case 0x7572: case 0x7612: case 0x76c0: {
        uint32_t loop = pc == 0x74c6 ? 0x74a2 : pc == 0x7572 ? 0x753e :
                        pc == 0x7612 ? 0x75f0 : 0x768e;
        word(6, CPU.d[6] - 1);
        return resume(10, (uint16_t)CPU.d[6] == 0xffff ? pc + 4 : loop);
    }
    case 0x74ca: case 0x7576: case 0x7616: case 0x76c4: {
        /* Rows subtract two here. A wrapped row has only 63 names. */
        bool row = pc >= 0x7616;
        word(7, sub16(CPU.d[7] - CPU.d[5], row ? 2 : 1));
        return resume(22, cond_lt() ? pc + (row ? 54 : 56) : pc + 6);
    }
    case 0x74d0: case 0x757c:
        CPU.cycles += 186;
        word(6, CPU.d[7]);
        CPU.d[5] = 64;
        set_destination(CPU.d[2] + (CPU.d[1] & 0x7e), false);
        return pc == 0x74d0 ? 0x74a2 : 0x753e;
    case 0x761c: case 0x76ca:
        CPU.cycles += 178;
        word(6, CPU.d[7]);
        CPU.d[5] = 120;
        word(1, CPU.d[1] & 0xff80);
        set_destination((uint16_t)CPU.d[1], true);
        return pc == 0x761c ? 0x75f0 : 0x768e;
    case 0x7502: case 0x75ae: case 0x764c: case 0x76fa:
        return return_to_caller(16);
    default: abort();
    }
}
static void save_registers(void) {
    for (int i = 6; i >= 0; --i) save(CPU.a[i]);
    for (int i = 7; i >= 0; --i) save(CPU.d[i]);
}

static void restore_registers(void) {
    for (int i = 0; i <= 7; ++i) CPU.d[i] = restore();
    for (int i = 0; i <= 6; ++i) CPU.a[i] = restore();
}

/* Start one pattern above the viewport when drawing a column, one
 * pattern to the left when drawing a row. Leftward movement repaints
 * two adjacent columns. A5 selects ground or overlay for that pass. */
static uint32_t edge(int dx, int dy, unsigned cycles, uint32_t back) {
    unsigned x = m68k_read16(VIEW_X);
    uint16_t y = m68k_read16(VIEW_Y) + dy;
    unsigned left = CPU.d[0] & 0x7e;
    uint16_t offset = ((CPU.d[0] ^ left) + dy * 16) & 0xfff;
    word(1, CPU.d[2] + offset + ((left + dx * 2) & 0x7e));
    uint16_t column = dy == -8 && dx <= 0 ?
                      asr16(x + dx * 8, 3) : (x >> 3) + dx;
    word(3, column & 0xfffc);
    word(5, y & 24);
    word(4, add16((column & 3) * 2, CPU.d[5]));
    CPU.d[0] = (uint32_t)(uint16_t)((int16_t)y >> 5) * 256;
    CPU.a[3] = CELLS + CPU.d[0] + sx16(CPU.d[3]);
    move_word(0, CPU.d[4]);
    return call(cycles, CPU.a[5], back);
}

static uint32_t choose_strip(uint32_t pc) {
    switch (pc) {
    case 0x76fc:
        word(1, (m68k_read16(VIEW_Y) << 4) & 0xf80);
        CPU.d[0] = add32(((m68k_read16(VIEW_X) >> 2) & 0x7e) + (uint16_t)CPU.d[1], CPU.d[2]);
        return return_to_caller(112);
    case 0x7718: return call(18, 0x76fc, 0x771a);
    case 0x771a: return edge(40, -8, 334, 0x776e);
    case 0x7770:
        save_registers();
        return call(150, 0x76fc, 0x7776);
    case 0x7776: return edge(-1, -8, 326, 0x77c6);
    case 0x77c6:
        restore_registers();
        return call(150, 0x76fc, 0x77ce);
    case 0x77ce: return edge(0, -8, 310, 0x781a);
    case 0x781c: return call(18, 0x76fc, 0x7820);
    case 0x7820: return edge(-1, 224, 330, 0x7872);
    case 0x7874:
        save_registers();
        restore_registers();
        return call(282, 0x76fc, 0x7880);
    case 0x7880: return edge(-1, 0, 306, 0x78ca);
    case 0x776e: case 0x781a: case 0x7872: case 0x78ca:
        return return_to_caller(16);
    default: abort();
    }
}

static uint32_t draw_edge(uint32_t target, uint32_t routine, bool overlay) {
    CPU.d[2] = m68k_read16(overlay ? 0xffe022 : 0xffe024);
    flags_logic16(CPU.d[2]);
    CPU.a[5] = routine;
    return call(54, target, m68k_cur_block + 14);
}

static void both_planes(unsigned address, uint16_t value) {
    value &= 1023;
    word(1, value);
    result((uint32_t)value * 0x10001);
    m68k_write32(address, CPU.d[0]);
}

static uint32_t scroll(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x78cc:
        save_registers();
        CPU.a[2] = SCROLL;
        m68k_write16(SCROLL + 220, CPU.d[0]);
        m68k_write16(SCROLL + 222, CPU.d[1]);
        for (unsigned axis = 0; axis < 2; ++axis) {
            uint32_t src = SCROLL + axis * 2;
            uint16_t pos = add16(m68k_read16(src), CPU.d[axis]);
            m68k_write16(src, pos);
            m68k_write16(VIEW_X + axis * 2, pos);
        }
        move_word(0, m68k_read16(SCROLL + 220));
        return resume(246, CPU.z ? 0x7954 : 0x78f0);
    case 0x78f0: return resume(10, CPU.n ? 0x7924 : 0x78f2);
    case 0x78f2: return draw_edge(0x7718, 0x7468, false);
    case 0x7900: return draw_edge(0x7718, 0x7504, true);
    case 0x7924: return draw_edge(0x7770, 0x7468, false);
    case 0x7932: return draw_edge(0x7770, 0x7504, true);
    case 0x790e: case 0x7940:
        both_planes(0xffe3b6, sub16(0, m68k_read16(pc == 0x790e ? CPU.a[2] : VIEW_X)));
        return resume(pc == 0x790e ? 62 : 56, 0x7954);
    case 0x7954:
        move_word(1, m68k_read16(CPU.a[2] + 222));
        return resume(22, CPU.z ? 0x79bc : 0x795a);
    case 0x795a: return resume(10, CPU.n ? 0x798e : 0x795c);
    case 0x795c: return draw_edge(0x781c, 0x75b0, false);
    case 0x796a: return draw_edge(0x781c, 0x764e, true);
    case 0x798e: return draw_edge(0x7874, 0x75b0, false);
    case 0x799c: return draw_edge(0x7874, 0x764e, true);
    case 0x7978: case 0x79aa:
        both_planes(0xffe3ba, m68k_read16(VIEW_Y));
        return resume(pc == 0x7978 ? 62 : 52, 0x79bc);
    case 0x79bc:
        CPU.cycles += 168;
        m68k_write16(CONTROL, 0x8f02);
        flags_logic16(0x8f02);
        restore_registers();
        return restore();
    default: return choose_strip(pc);
    }
}

/* $79CA splits a move into two redraws. For -6..-1 the remainder
 * passes through +7 ($7A06/$7A1A) before the subtraction clears it. */
static uint32_t split_scroll(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x79ca:
        CPU.a[7] -= 4;
        m68k_write16(CPU.a[7] + 2, CPU.d[1]);
        m68k_write16(CPU.a[7], CPU.d[0]);
        cmp16(CPU.d[0], 7);
        return resume(42, cond_le() ? 0x79d8 : 0x79d4);
    case 0x79d4: case 0x79e8:
        move_word(pc == 0x79e8, 7);
        return resume(8, pc + 4);
    case 0x79d8: case 0x79ec:
        cmp16(CPU.d[pc == 0x79ec], -7);
        return resume(22, cond_ge() ? pc + 10 : pc + 6);
    case 0x79de: case 0x79f2:
        move_word(pc == 0x79f2, -7);
        return resume(8, pc + 4);
    case 0x79e2:
        cmp16(CPU.d[1], 7);
        return resume(22, cond_le() ? 0x79ec : 0x79e8);
    case 0x79f6: return call(24, 0x78cc, 0x79fa);
    case 0x79fa:
        CPU.d[0] = sx16(m68k_read16(CPU.a[7]));
        CPU.d[1] = sx16(m68k_read16(CPU.a[7] + 2));
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(34, CPU.n ? 0x7a02 : 0x7a0a);
    case 0x7a02: case 0x7a16: {
        unsigned i = pc == 0x7a16;
        word(i, add16(CPU.d[i], 7));
        return resume(18, cond_le() ? pc + 16 : pc + 4);
    }
    case 0x7a06: case 0x7a1a:
        move_word(pc == 0x7a1a, 7);
        return resume(8, pc + 4);
    case 0x7a0a: case 0x7a1e: {
        unsigned i = pc == 0x7a1e;
        word(i, sub16(CPU.d[i], 7));
        return resume(18, cond_ge() ? pc + 8 : pc + 4);
    }
    case 0x7a0e: case 0x7a22:
        move_word(pc == 0x7a22, 0);
        return resume(8, pc + 4);
    case 0x7a12:
        flags_logic16(CPU.d[1]);
        return resume(14, CPU.n ? 0x7a16 : 0x7a1e);
    case 0x7a26: return resume(16, 0x78cc);
    default: abort();
    }
}
/* $5980 consumes up to sixteen pixels from each pending displacement.
 * Once both axes are idle the active word is cleared. */
static uint32_t pending_move(void) {
    uint32_t p = CPU.a[3];
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x5980:
        move_word(0, m68k_read16(p + 38));
        return resume(22, cond_gt() ? 0x59a4 : 0x5986);
    case 0x5986: return resume(10, cond_lt() ? 0x599a : 0x598a);
    case 0x598a: case 0x59ac:
        move_word(1, m68k_read16(p + 40));
        return resume(22, cond_gt() ? 0x59c0 : pc + 6);
    case 0x5990: return resume(10, cond_lt() ? 0x59b6 : 0x5994);
    case 0x5994:
        m68k_write16(p + 32, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return return_to_caller(28);
    case 0x599a: case 0x59b6:
        CPU.d[2] = add16(CPU.d[pc == 0x59b6], 16);
        return resume(22, cond_ge() ? pc + 18 : pc + 6);
    case 0x59a0: case 0x59bc:
        CPU.d[pc == 0x59bc] = (uint32_t)-16;
        flags_logic32(-16);
        return resume(18, pc + 12);
    case 0x59a4: case 0x59c0:
        CPU.d[2] = (uint32_t)-16;
        word(2, add16(CPU.d[pc == 0x59c0], -16));
        return resume(22, cond_le() ? pc + 8 : pc + 6);
    case 0x59aa: case 0x59c6:
        CPU.d[pc == 0x59c6] = 16;
        flags_logic32(16);
        return resume(8, pc + 2);
    case 0x59b2: return resume(10, CPU.z ? 0x59c8 : 0x59b6);
    case 0x59c8:
        for (unsigned axis = 0; axis < 2; ++axis) {
            m68k_write16(p + 34 + axis * 2, CPU.d[axis]);
            uint32_t rem = p + 38 + axis * 2;
            m68k_write16(rem, sub16(m68k_read16(rem), CPU.d[axis]));
        }
        return return_to_caller(64);
    default: abort();
    }
}

/* $5E26 uses a 0..4 draw on each axis. The comparison is centred
 * around two but the resulting displacement uses the whole draw. */
static uint32_t shake(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x5e26:
        flags_logic32(m68k_read32(HOME));
        return resume(30, CPU.z ? 0x5edc : 0x5e30);
    case 0x5e30:
        CPU.z = !(m68k_read8(0xffe41b) & 32);
        return resume(26, CPU.z ? 0x5e3a : 0x5e42);
    case 0x5e3a:
        flags_logic16(m68k_read16(COUNTDOWN));
        return resume(26, cond_gt() ? 0x5e74 : 0x5e42);
    case 0x5e42:
        for (unsigned i = 0; i < 4; i += 2) {
            uint16_t delta = sub16(m68k_read16(HOME + i), m68k_read16(VIEW_X + i));
            m68k_write16(OFFSET + i, delta);
        }
        m68k_write32(HOME, 0);
        m68k_write16(COUNTDOWN, 0);
        result(1);
        return return_to_caller(156);
    case 0x5e74: case 0x5e9e:
        if (pc == 0x5e9e) m68k_write16(OFFSET, CPU.d[1]);
        word(0, 0);
        move_word(1, 4);
        return pc == 0x5e74 ? call(40, 0xc0c, 0x5e80) : call(56, 0xc0c, 0x5eb0);
    case 0x5e80: case 0x5eb0: {
        unsigned axis = pc == 0x5e80 ? 0 : 2;
        word(1, sx8(CPU.d[0]));
        word(0, sub16(CPU.d[1] - 2 + m68k_read16(VIEW_X + axis), m68k_read16(HOME + axis)));
        cmp16(CPU.d[0], 4);
        return resume(66, cond_gt() ? pc + 28 : pc + 22);
    }
    case 0x5e96: case 0x5ec6:
        cmp16(CPU.d[0], -4);
        return resume(22, cond_ge() ? pc + 8 : pc + 6);
    case 0x5e9c: case 0x5ecc:
        word(1, sub16(0, CPU.d[1]));
        return resume(4, pc + 2);
    case 0x5ece:
        m68k_write16(OFFSET + 2, CPU.d[1]);
        m68k_write16(COUNTDOWN, sub16(m68k_read16(COUNTDOWN), 1));
        result(1);
        return resume(44, 0x5edc);
    case 0x5edc: return return_to_caller(16);
    default: abort();
    }
}

native_fn map_scroll_lookup(uint32_t pc) {
    if (pc >= 0x5980 && pc <= 0x59c8) return pending_move;
    if (pc >= 0x5e26 && pc <= 0x5edc) return shake;
    if (pc >= 0x7468 && pc <= 0x76fa) return strip;
    if (pc >= 0x76fc && pc <= 0x79bc) return scroll;
    if (pc >= 0x79ca && pc <= 0x7a26) return split_scroll;
    return NULL;
}
