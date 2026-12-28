/* $0064D2 and $00706C. The game and building placement share the
 * velocity calculation. Keep the two independent time lines: each
 * branch, update and clamp can yield before the following block.
 * The optional mouse overrides still live in cursor.c. */
#include "unit_internal.h"

enum {
    CURSOR = 0xffbf12, FRACTION = 0xffbf3c, EXTENTS = 0x64f2,
    ONE = 0x10000, SNAP = 0x2c000, CAP = 0x30000
};

static uint32_t swap_halves(uint32_t n) {
    return (n << 16) | (n >> 16);
}

/* These 10 blocks are identical for both axes on both screens.
 * The offset from the first SWAP is the same in all four copies. */
static uint32_t velocity(uint32_t start) {
    uint32_t pc = m68k_cur_block;
    switch (pc - start) {
    case 0:
        CPU.d[0] = asr32(swap_halves(CPU.d[0]), 4);
        cmp32(CPU.d[0], ONE);
        return resume(52, cond_ge() ? start + 44 : pc + 12);
    case 12:
        cmp32(CPU.d[0], -ONE);
        return resume(32, cond_le() ? start + 44 : pc + 10);
    case 22:
        flags_logic32(CPU.d[0]);
        return resume(14, CPU.z ? start + 44 : pc + 6);
    case 28: return resume(10, CPU.n ? pc + 10 : pc + 2);
    case 30:
        result(ONE);
        return resume(22, start + 44);
    case 38:
        result(-ONE);
        return resume(12, start + 44);
    case 44:
        cmp32(CPU.d[0], SNAP);
        return resume(32, cond_le() ? pc + 14 : pc + 8);
    case 52:
        result(CAP);
        return resume(12, pc + 6);
    case 58:
        cmp32(CPU.d[0], -SNAP);
        return resume(32, cond_ge() ? pc + 14 : pc + 8);
    case 66:
        result(-CAP);
        return resume(12, pc + 6);
    default: abort();
    }
}

static uint32_t index_of_shape(uint32_t cursor) {
    CPU.a[2] = sx16(m68k_read16(cursor + 6));
    CPU.a[2] = m68k_read32(CPU.a[2] + 8);
    uint16_t doubled = m68k_read16(CPU.a[2]) * 2;
    word(3, add16(doubled, doubled));
    return EXTENTS + sx16(CPU.d[3]);
}

/* During placement the outline's centre drives the threshold.
 * D4 and D5 hold its half extents, in pixels. */
static uint32_t placement_zone(void) {
    uint32_t pc = m68k_cur_block;
    bool y = pc >= 0x6600;
    unsigned r = y ? 5 : 4;
    switch (pc) {
    case 0x64d2:
        CPU.a[0] = CURSOR;
        CPU.d[0] = m68k_read16(CURSOR);
        index_of_shape(CURSOR);
        return resume(110, 0x6516);
    case 0x6516:
        word(4, sub16(0, m68k_read16(EXTENTS + sx16(CPU.d[3])) - 120));
        word(5, m68k_read16(EXTENTS + 2 + sx16(CPU.d[3])));
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(58, cond_lt() ? 0x6536 : 0x6528);
    case 0x6600:
        CPU.d[0] = m68k_read16(CPU.a[0] + 2);
        word(5, sub16(0, CPU.d[5] - 82));
        cmp16(CPU.d[0], CPU.d[5]);
        return resume(50, cond_lt() ? 0x661e : 0x6610);
    case 0x6528: case 0x6610:
        word(r, add16(CPU.d[r], y ? 60 : 80));
        cmp16(CPU.d[0], CPU.d[r]);
        return resume(26, cond_gt() ? pc + 18 : pc + 8);
    case 0x6530: case 0x6618:
        CPU.d[2] = 0;
        flags_logic32(0);
        return resume(18, y ? 0x668a : 0x659e);
    case 0x6536: case 0x661e:
        word(0, sub16(CPU.d[0], CPU.d[r]));
        return resume(14, pc + 6);
    case 0x653a: case 0x6622:
        word(0, sub16(CPU.d[0], CPU.d[r]));
        return resume(4, pc + 2);
    default: abort();
    }
}

static uint32_t gameplay_zone(void) {
    uint32_t pc = m68k_cur_block;
    bool y = pc >= 0x7124;
    switch (pc) {
    case 0x706c: case 0x7124:
        if (!y) CPU.a[0] = CURSOR;
        CPU.d[0] = m68k_read16(CPU.a[0] + (y ? 2 : 0));
        cmp16(CPU.d[0], y ? 82 : 120);
        if (y) return resume(42, cond_lt() ? 0x713c : 0x7130);
        return resume(58, cond_lt() ? 0x7088 : 0x707c);
    case 0x707c: case 0x7130:
        cmp16(CPU.d[0], y ? 142 : 200);
        return resume(22, cond_gt() ? pc + 18 : pc + 6);
    case 0x7082: case 0x7136:
        CPU.d[2] = 0;
        flags_logic32(0);
        return resume(18, y ? 0x71ac : 0x70f4);
    case 0x7088: case 0x713c:
        word(0, sub16(CPU.d[0], y ? 82 : 120));
        return resume(22, pc + 10);
    case 0x708e: case 0x7142:
        word(0, sub16(CPU.d[0], y ? 142 : 200));
        return resume(12, pc + 4);
    default: abort();
    }
}

static uint32_t apply(void) {
    uint32_t pc = m68k_cur_block;
    bool y = (pc >= 0x666c && pc < 0x6700) || pc >= 0x718e;
    unsigned axis = y ? 2 : 0;
    uint32_t pos = CPU.a[0] + axis;
    uint32_t out = CPU.a[3] + 34 + axis;
    uint32_t camera = 0xffe3be + axis;
    uint32_t limit = y ? 0xffe3d0 : 0xffe3d4;
    uint32_t done = pc < 0x7000 ? (y ? 0x66f4 : 0x6600) : (y ? 0x71e0 : 0x7124);
    switch (pc) {
    case 0x6584: case 0x666c: case 0x70da: case 0x718e: {
        uint32_t old = m68k_read16(pos);
        uint32_t fixed = (old << 16) | m68k_read16(FRACTION + axis);
        CPU.d[1] = swap_halves(fixed - CPU.d[0]);
        m68k_write16(FRACTION + axis, CPU.d[1] >> 16);
        m68k_write16(pos, CPU.d[1]);
        word(2, sub16(old, CPU.d[1]));
        return resume(y ? 80 : 72, pc + (y ? 30 : 26));
    }
    case 0x659e: case 0x668a: case 0x70f4: case 0x71ac:
        m68k_write16(out, CPU.d[2]);
        word(2, sub16(CPU.d[2] + m68k_read16(camera), m68k_read16(limit - 2)));
        return resume(46, cond_gt() ? pc + (y ? 26 : 24) : pc + 14);
    case 0x65ac: case 0x6698: case 0x7102: case 0x71ba:
    case 0x711e: case 0x71d8: {
        bool upper = pc == 0x711e || pc == 0x71d8;
        m68k_write16(out, m68k_read16(out) - CPU.d[2]);
        m68k_write16(pos, add16(m68k_read16(pos), CPU.d[2]));
        return resume((upper ? 20 : 30) + (y ? 4 : 0), done);
    }
    case 0x65b6: case 0x66a4: case 0x710c: case 0x71c6:
        word(0, m68k_read16(limit) - 1);
        word(2, sub16(m68k_read16(out) + m68k_read16(camera), CPU.d[0]));
        return resume(58, cond_lt() ? done : pc + 18);
    case 0x65c8: case 0x66b6: {
        /* At the far edge the full footprint still has to fit. */
        m68k_write16(out, m68k_read16(out) - CPU.d[2]);
        m68k_write16(pos, m68k_read16(pos) + CPU.d[2]);
        uint32_t shape = index_of_shape(CPU.a[0]);
        CPU.a[2] = EXTENTS;
        word(0, m68k_read16(limit) + (y ? 223 : 319));
        unsigned far = m68k_read16(out) + m68k_read16(camera) + m68k_read16(pos)
                     + 2 * m68k_read16(shape + axis);
        word(2, sub16(far, CPU.d[0]));
        return resume(y ? 186 : 178, cond_lt() ? done : pc + (y ? 58 : 54));
    }
    case 0x65fe: case 0x66f0:
        m68k_write16(pos, sub16(m68k_read16(pos), CPU.d[2]));
        return resume(y ? 12 : 8, done);
    default: abort();
    }
}

static uint32_t pan(void) {
    uint32_t pc = m68k_cur_block;
    if (pc < 0x653c || (pc >= 0x6600 && pc < 0x6624)) return placement_zone();
    if ((pc >= 0x706c && pc < 0x7092) || (pc >= 0x7124 && pc < 0x7146))
        return gameplay_zone();
    if (pc < 0x6584) return velocity(0x653c);
    if (pc >= 0x6624 && pc < 0x666c) return velocity(0x6624);
    if (pc >= 0x7092 && pc < 0x70da) return velocity(0x7092);
    if (pc >= 0x7146 && pc < 0x718e) return velocity(0x7146);
    return apply();
}

native_fn cursor_pan_lookup(uint32_t pc) {
    if (pc >= 0x64d2 && pc < 0x66f4) return pan;
    if (pc >= 0x706c && pc < 0x71e0) return pan;
    return NULL;
}
